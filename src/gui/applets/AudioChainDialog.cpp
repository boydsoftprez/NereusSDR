// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 J.J. Boyd (KG4VCF)
#include "gui/applets/AudioChainDialog.h"

#include "core/AudioEngine.h"
#include "core/AppSettings.h"
#include "core/RxChannel.h"
#include "core/TxChannel.h"
#include "core/WdspTypes.h"
#include "models/RadioModel.h"
#include "models/RxEqModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"

#include <QCheckBox>
#include <QFont>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHideEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QSpinBox>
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
    auto* label = new QLabel(QStringLiteral("—"), parent);
    label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    label->setMinimumWidth(80);
    label->setContentsMargins(6, 0, 6, 0);
    label->setStyleSheet(QStringLiteral("color: #c8d8e8; font-family: Consolas;"));
    return label;
}

// Attack preset for the RX/TX audio guard: how fast it steps down 1 dB once
// the signal is hot. Stored as a short string for the applet poll.
QComboBox* addGuardAttackCombo(QHBoxLayout* row, QWidget* parent,
                               const QString& key, QCheckBox* guard)
{
    row->addSpacing(8);
    auto* label = new QLabel(QObject::tr("Attack"), parent);
    label->setStyleSheet(QStringLiteral("color: #8fa8c0; font-size: 10px;"));
    row->addWidget(label);

    auto* combo = new QComboBox(parent);
    combo->setAccessibleName(QObject::tr("Guard attack"));
    combo->addItem(QObject::tr("Fast 100 ms"), QStringLiteral("fast"));
    combo->addItem(QObject::tr("Normal 250 ms"), QStringLiteral("normal"));
    combo->addItem(QObject::tr("Slow 500 ms"), QStringLiteral("slow"));
    const QString value = AppSettings::instance()
        .value(key, QStringLiteral("normal")).toString().trimmed().toLower();
    int index = combo->findData(value);
    if (index < 0) { index = 1; }
    combo->setCurrentIndex(index);
    combo->setToolTip(QObject::tr(
        "How fast the guard steps down 1 dB after the signal goes hot: "
        "Fast 100 ms, Normal 250 ms, Slow 500 ms. A step is always confirmed "
        "by hot polls first."));
    QObject::connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                     parent, [key, combo](int) {
        AppSettings& s = AppSettings::instance();
        s.setValue(key, combo->currentData().toString());
        s.save();
    });
    combo->setEnabled(guard->isChecked());
    QObject::connect(guard, &QCheckBox::toggled, combo, &QWidget::setEnabled);
    row->addWidget(combo);
    return combo;
}

// Release preset for the RX/TX audio guard. It is stored as a short string
// so the applet polls it without extra parsing.
QComboBox* addGuardReleaseCombo(QHBoxLayout* row, QWidget* parent,
                                const QString& key, QCheckBox* guard)
{
    row->addSpacing(8);
    auto* label = new QLabel(QObject::tr("Release"), parent);
    label->setStyleSheet(QStringLiteral("color: #8fa8c0; font-size: 10px;"));
    row->addWidget(label);

    auto* combo = new QComboBox(parent);
    combo->setAccessibleName(QObject::tr("Guard release"));
    combo->addItem(QObject::tr("Fast 1 s"), QStringLiteral("fast"));
    combo->addItem(QObject::tr("Normal 3 s"), QStringLiteral("normal"));
    combo->addItem(QObject::tr("Slow 10 s"), QStringLiteral("slow"));
    combo->addItem(QObject::tr("Hold (Reset only)"), QStringLiteral("hold"));
    const QString value = AppSettings::instance()
        .value(key, QStringLiteral("normal")).toString().trimmed().toLower();
    int index = combo->findData(value);
    if (index < 0) { index = 1; }
    combo->setCurrentIndex(index);
    combo->setToolTip(QObject::tr(
        "How long the guard waits for a genuinely weaker signal before "
        "recovering, then how fast it walks back: Fast 1 s/2 dB per s, "
        "Normal 3 s/1 dB per s, Slow 10 s/0.5 dB per s, Hold = Reset only. "
        "TX waits at least 10 s while keyed so speech gaps do not pump."));
    QObject::connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                     parent, [key, combo](int) {
        AppSettings& s = AppSettings::instance();
        s.setValue(key, combo->currentData().toString());
        s.save();
    });
    combo->setEnabled(guard->isChecked());
    QObject::connect(guard, &QCheckBox::toggled, combo, &QWidget::setEnabled);
    row->addWidget(combo);
    return combo;
}

TxChannel::StageGuardStage txGuardStageForKey(const QString& key)
{
    if (key == QStringLiteral("cfc")) {
        return TxChannel::StageGuardStage::Cfc;
    }
    if (key == QStringLiteral("comp")) {
        return TxChannel::StageGuardStage::Comp;
    }
    if (key == QStringLiteral("alc")) {
        return TxChannel::StageGuardStage::Alc;
    }
    if (key == QStringLiteral("leveler")) {
        return TxChannel::StageGuardStage::Leveler;
    }
    return TxChannel::StageGuardStage::Eq;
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
    resize(760, 620);

    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(10, 10, 10, 10);
    outer->setSpacing(6);

    auto* title = new QLabel(path == Path::Tx
                                 ? tr("Transmit audio — signal order")
                                 : tr("Receive audio — signal order"),
                             this);
    QFont titleFont = title->font();
    titleFont.setBold(true);
    title->setFont(titleFont);
    outer->addWidget(title);

    m_note = new QLabel(this);
    m_note->setWordWrap(true);
    m_note->setStyleSheet(QStringLiteral("color: #8fa8c0; font-size: 10px;"));
    m_note->setText(path == Path::Tx
        ? tr("Meters read the WDSP TX chain. Level meters show the signal at each "
             "stage; the applet's LEV/CFC/ALC badges show gain reduction (GR). "
             "Mic gain, EQ, CFC, PROC and leveler adjust on their existing "
             "controls. ALC and the bandpass are always in line.")
        : tr("Meters read the selected receiver. RX EQ placement (pre/post-AGC) "
             "and the active NR stage's position are set in Placement; defaults "
             "keep the Nereus order. AF and master volume are the last two stages."));
    outer->addWidget(m_note);

    if (path == Path::Tx) {
        auto* guardRow = new QHBoxLayout;
        m_driveGuard = new QCheckBox(tr("Drive guard (trim input on overdrive)"), this);
        m_driveGuard->setChecked(
            AppSettings::instance().value(QStringLiteral("tx/driveGuard"),
                                          QStringLiteral("True")).toString()
            != QStringLiteral("False"));
        m_driveGuard->setToolTip(tr("Slow input ALC: reduces the mic/panel drive "
                                    "when the mic is hot, the output clips, or the "
                                    "ALC is pinned. Only attenuates; the saved mic "
                                    "gain and the EQ/CFC/PROC settings are untouched."));
        connect(m_driveGuard, &QCheckBox::toggled, this, [](bool on) {
            AppSettings& s = AppSettings::instance();
            s.setValue(QStringLiteral("tx/driveGuard"),
                       on ? QStringLiteral("True") : QStringLiteral("False"));
            s.save();
        });
        guardRow->addWidget(m_driveGuard);
        auto* testGuard = new QPushButton(tr("Test −12 dB"), this);
        testGuard->setToolTip(tr("Apply a temporary −12 dB drive-guard trim for "
                                 "3 seconds so the GUARD badge and the output row "
                                 "can be checked without overdriving."));
        testGuard->setEnabled(m_driveGuard->isChecked());
        connect(m_driveGuard, &QCheckBox::toggled, testGuard, &QWidget::setEnabled);
        connect(testGuard, &QPushButton::clicked, this, [this]() {
            if (!m_model) { return; }
            TxChannel* tx = m_model->txChannel();
            if (!tx) { return; }
            QPointer<TxChannel> guard(tx);
            const double previous = tx->autoDriveTrimDb();
            tx->setAutoDriveTrimDb(-12.0);
            QTimer::singleShot(3000, this, [guard, previous]() {
                if (guard) { guard->setAutoDriveTrimDb(previous); }
            });
        });
        guardRow->addWidget(testGuard);
        auto* resetGuard = new QPushButton(tr("Reset"), this);
        resetGuard->setToolTip(tr("Release the drive-guard input trim immediately."));
        connect(resetGuard, &QPushButton::clicked, this, [this]() {
            if (!m_model) { return; }
            if (TxChannel* tx = m_model->txChannel()) {
                tx->setAutoDriveTrimDb(0.0);
            }
        });
        guardRow->addWidget(resetGuard);
        guardRow->addStretch(1);
        outer->addLayout(guardRow);

        auto* speedRow = new QHBoxLayout;
        m_txGuardAttack = addGuardAttackCombo(
            speedRow, this, QStringLiteral("tx/guardAttack"), m_driveGuard);
        m_txGuardRelease = addGuardReleaseCombo(
            speedRow, this, QStringLiteral("tx/guardRelease"), m_driveGuard);
        speedRow->addStretch(1);
        outer->addLayout(speedRow);
        buildPowerHoldGroup(outer);
        buildStageGuardGroup(outer);
    }

    if (path == Path::Rx) {
        auto* placement = new QGroupBox(tr("Placement"), this);
        auto* grid = new QGridLayout(placement);
        grid->setContentsMargins(8, 6, 8, 6);
        grid->setHorizontalSpacing(8);
        grid->setVerticalSpacing(4);
        grid->setColumnStretch(1, 1);

        grid->addWidget(new QLabel(tr("RX EQ"), placement), 0, 0);
        m_rxEqPlacement = new QComboBox(placement);
        m_rxEqPlacement->setAccessibleName(tr("RX EQ placement"));
        m_rxEqPlacement->addItem(tr("Post-AGC (default)"), 1);
        m_rxEqPlacement->addItem(tr("Pre-AGC"), 0);
        m_rxEqPlacement->setToolTip(tr("Pre-AGC puts the curve in the AGC's path. "
                                       "Post-AGC keeps the curve, the NR estimate "
                                       "and the AGC independent."));
        grid->addWidget(m_rxEqPlacement, 0, 1);
        m_rxEqPlacementNote = new QLabel(tr("applies at next key"), placement);
        m_rxEqPlacementNote->setStyleSheet(QStringLiteral("color: #8fa8c0; font-size: 10px;"));
        grid->addWidget(m_rxEqPlacementNote, 0, 2);
        connect(m_rxEqPlacement, QOverload<int>::of(&QComboBox::activated), this,
                [this](int index) {
            if (!m_model) { return; }
            m_model->rxEqModel().setRxEqPosition(
                m_rxEqPlacement->itemData(index).toInt());
        });

        grid->addWidget(new QLabel(tr("Noise reduction"), placement), 1, 0);
        m_nrPlacement = new QComboBox(placement);
        m_nrPlacement->setAccessibleName(tr("Noise reduction placement"));
        m_nrPlacement->addItem(tr("Post-AGC (default)"), 1);
        m_nrPlacement->addItem(tr("Pre-AGC"), 0);
        m_nrPlacement->setToolTip(tr("Live. Sets the position of the active NR "
                                     "stage (NR1, NR2 or NR3); the other NR "
                                     "stages keep their own setting."));
        grid->addWidget(m_nrPlacement, 1, 1);
        auto* nrNote = new QLabel(tr("live"), placement);
        nrNote->setStyleSheet(QStringLiteral("color: #8fa8c0; font-size: 10px;"));
        grid->addWidget(nrNote, 1, 2);
        connect(m_nrPlacement, QOverload<int>::of(&QComboBox::activated), this,
                [this](int index) {
            if (!m_model) { return; }
            SliceModel* slice = m_model->activeSlice();
            if (!slice) { return; }
            const NrPosition position = m_nrPlacement->itemData(index).toInt() == 0
                ? NrPosition::PreAgc
                : NrPosition::PostAgc;
            switch (slice->activeNr()) {
            case NrSlot::NR1: slice->setNr1Position(position); break;
            case NrSlot::NR2: slice->setNr2Position(position); break;
            case NrSlot::NR3: slice->setNr3Position(position); break;
            default: break;
            }
        });

        auto* resetPlacement = new QPushButton(tr("Reset"), placement);
        resetPlacement->setToolTip(tr("Set RX EQ and the active NR stage back to "
                                       "Post-AGC."));
        grid->addWidget(resetPlacement, 2, 0, 1, 3);
        connect(resetPlacement, &QPushButton::clicked, this, [this]() {
            if (!m_model) { return; }
            m_model->rxEqModel().setRxEqPosition(1);
            SliceModel* slice = m_model->activeSlice();
            if (!slice) { return; }
            switch (slice->activeNr()) {
            case NrSlot::NR1: slice->setNr1Position(NrPosition::PostAgc); break;
            case NrSlot::NR2: slice->setNr2Position(NrPosition::PostAgc); break;
            case NrSlot::NR3: slice->setNr3Position(NrPosition::PostAgc); break;
            default: break;
            }
        });

        outer->addWidget(placement);

        auto* guardRow = new QHBoxLayout;
        m_rxGuard = new QCheckBox(tr("RX audio guard (trim EQ on overdrive)"), this);
        // Off by default, like every other stage guard. Thetis has no
        // equivalent, and an on-by-default attenuator makes receive audio
        // quieter than Thetis for no visible reason.
        m_rxGuard->setChecked(
            AppSettings::instance().value(QStringLiteral("rx/audioGuard"),
                                          QStringLiteral("False")).toString()
            != QStringLiteral("False"));
        m_rxGuard->setToolTip(tr("Ratchet the graphic-EQ preamp down when the "
                                 "post-EQ audio reaches full scale. The saved "
                                 "curve and the AF/master settings are untouched."));
        connect(m_rxGuard, &QCheckBox::toggled, this, [](bool on) {
            AppSettings& s = AppSettings::instance();
            s.setValue(QStringLiteral("rx/audioGuard"),
                       on ? QStringLiteral("True") : QStringLiteral("False"));
            s.save();
        });
        guardRow->addWidget(m_rxGuard);
        auto* testRxGuard = new QPushButton(tr("Test −6 dB"), this);
        testRxGuard->setToolTip(tr("Apply a temporary −6 dB RX guard trim for "
                                   "3 seconds so the GUARD value can be checked."));
        testRxGuard->setEnabled(m_rxGuard->isChecked());
        connect(m_rxGuard, &QCheckBox::toggled, testRxGuard, &QWidget::setEnabled);
        connect(testRxGuard, &QPushButton::clicked, this, [this]() {
            if (!m_model) { return; }
            SliceModel* slice = m_model->activeSlice();
            if (!slice) { return; }
            RxChannel* rx = m_model->rxChannelForSlice(slice->sliceIndex());
            if (!rx) { return; }
            QPointer<RxChannel> guard(rx);
            const double previous = rx->eqPreampTrimDb();
            rx->setEqPreampTrimDb(-6.0);
            QTimer::singleShot(3000, this, [guard, previous]() {
                if (guard) { guard->setEqPreampTrimDb(previous); }
            });
        });
        auto* resetRxGuard = new QPushButton(tr("Reset"), this);
        resetRxGuard->setToolTip(tr("Release the RX guard EQ-preamp trim immediately."));
        connect(resetRxGuard, &QPushButton::clicked, this, [this]() {
            if (!m_model) { return; }
            SliceModel* slice = m_model->activeSlice();
            if (!slice) { return; }
            if (RxChannel* rx = m_model->rxChannelForSlice(slice->sliceIndex())) {
                rx->setEqPreampTrimDb(0.0);
            }
        });
        guardRow->addWidget(testRxGuard);
        guardRow->addWidget(resetRxGuard);
        guardRow->addStretch(1);
        outer->addLayout(guardRow);

        auto* speedRow = new QHBoxLayout;
        m_rxGuardAttack = addGuardAttackCombo(
            speedRow, this, QStringLiteral("rx/guardAttack"), m_rxGuard);
        m_rxGuardRelease = addGuardReleaseCombo(
            speedRow, this, QStringLiteral("rx/guardRelease"), m_rxGuard);
        speedRow->addStretch(1);
        outer->addLayout(speedRow);
        buildStageGuardGroup(outer);
    }

    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto* body = new QWidget(scroll);
    m_rowsLayout = new QVBoxLayout(body);
    m_rowsLayout->setContentsMargins(0, 0, 0, 0);
    m_rowsLayout->setSpacing(4);

    const QStringList txStages = {
        tr("Mic / panel gain"), tr("TX EQ"), tr("Leveler"), tr("CFC"),
        tr("PROC / COMP"), tr("TX bandpass"), tr("ALC"), tr("TX output"),
        tr("MON / monitor") };
    const QStringList rxStages = {
        tr("NB"), tr("NB2"), tr("SNB"), tr("ANF"), tr("Bandpass (pre-AGC)"),
        tr("AGC"), tr("Noise reduction"), tr("Bandpass (post-AGC)"), tr("RX EQ"),
        tr("APF"), tr("Dolly"), tr("AF (slice)"), tr("Master volume"),
        tr("Output (post-resampler)") };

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

void AudioChainDialog::showEvent(QShowEvent* event)
{
    QDialog::showEvent(event);
    if (m_model) {
        SliceModel* slice = m_model->activeSlice();
        if (RxChannel* rx = slice ? m_model->rxChannelForSlice(slice->sliceIndex())
                                  : nullptr) {
            rx->setRxProbesEnabled(true);
        }
    }
}

void AudioChainDialog::hideEvent(QHideEvent* event)
{
    if (m_model) {
        SliceModel* slice = m_model->activeSlice();
        if (RxChannel* rx = slice ? m_model->rxChannelForSlice(slice->sliceIndex())
                                  : nullptr) {
            rx->setRxProbesEnabled(false);
        }
    }
    QDialog::hideEvent(event);
}

void AudioChainDialog::buildPowerHoldGroup(QVBoxLayout* outer)
{
    if (outer == nullptr || m_path != Path::Tx) {
        return;
    }

    auto* group = new QGroupBox(tr("Power hold"), this);
    group->setToolTip(tr(
        "Slow outer loop around the ALC: holds the RF Power setting by "
        "trimming the post-chain TX gain from the selected sensor. The saved "
        "power and drive are never changed."));
    auto* grid = new QGridLayout(group);
    grid->setContentsMargins(10, 8, 10, 8);
    grid->setHorizontalSpacing(10);
    grid->setVerticalSpacing(6);
    grid->setColumnStretch(6, 1);

    m_powerHold = new QCheckBox(tr("Hold TX power at the RF Power setting"),
                                group);
    m_powerHold->setChecked(
        AppSettings::instance().value(QStringLiteral("tx/powerHold/enabled"),
                                      QStringLiteral("False")).toString()
        != QStringLiteral("False"));
    m_powerHold->setToolTip(tr(
        "Target follows the RF Power row in its own units (W or %). Choose "
        "the measured source below. Only runs while keyed."));
    connect(m_powerHold, &QCheckBox::toggled, this, [this](bool on) {
        AppSettings& s = AppSettings::instance();
        s.setValue(QStringLiteral("tx/powerHold/enabled"),
                   on ? QStringLiteral("True") : QStringLiteral("False"));
        s.save();
        if (!on && m_model) { m_model->resetPowerHold(); }
    });
    grid->addWidget(m_powerHold, 0, 0, 1, 3);

    auto* maxLabel = new QLabel(tr("Max correction:"), group);
    maxLabel->setStyleSheet(QStringLiteral("color: #8fa8c0; font-size: 10px;"));
    grid->addWidget(maxLabel, 0, 3);
    m_powerHoldMax = new QDoubleSpinBox(group);
    m_powerHoldMax->setRange(0.5, 12.0);
    m_powerHoldMax->setSingleStep(0.5);
    m_powerHoldMax->setDecimals(1);
    m_powerHoldMax->setSuffix(tr(" dB"));
    m_powerHoldMax->setMinimumWidth(88);
    m_powerHoldMax->setValue(AppSettings::instance()
                                 .value(QStringLiteral("tx/powerHold/maxTrimDb"), 6.0)
                                 .toDouble());
    m_powerHoldMax->setToolTip(tr(
        "Largest temporary post-chain gain correction the servo may apply."));
    connect(m_powerHoldMax, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, [](double value) {
        AppSettings& s = AppSettings::instance();
        s.setValue(QStringLiteral("tx/powerHold/maxTrimDb"), value);
        s.save();
    });
    grid->addWidget(m_powerHoldMax, 0, 4);

    auto* reset = new QPushButton(tr("Reset"), group);
    reset->setToolTip(tr("Release the Power Hold trim immediately."));
    connect(reset, &QPushButton::clicked, this, [this]() {
        if (m_model) { m_model->resetPowerHold(); }
    });
    grid->addWidget(reset, 0, 5);

    // Sensor choice and the servo's step interval (its attack/release).
    auto* controls = new QHBoxLayout;
    controls->setSpacing(8);

    auto* sensorLabel = new QLabel(tr("Sensor:"), group);
    sensorLabel->setStyleSheet(QStringLiteral("color: #8fa8c0; font-size: 10px;"));
    controls->addWidget(sensorLabel);

    m_powerHoldSensor = new QComboBox(group);
    m_powerHoldSensor->addItem(tr("WaveNode peak"),
                               QStringLiteral("wavenode"));
    m_powerHoldSensor->addItem(tr("WaveNode average"),
                               QStringLiteral("wavenodeavg"));
    m_powerHoldSensor->addItem(tr("Anvelina TX output"),
                               QStringLiteral("radio"));
    const QString savedSource = AppSettings::instance()
        .value(QStringLiteral("tx/powerHold/sensorSource"),
               QStringLiteral("wavenode")).toString().trimmed().toLower();
    int sensorIndex = m_powerHoldSensor->findData(savedSource);
    if (sensorIndex < 0) { sensorIndex = 0; }
    m_powerHoldSensor->setCurrentIndex(sensorIndex);
    m_powerHoldSensor->setMinimumWidth(150);
    m_powerHoldSensor->setToolTip(tr(
        "WaveNode fwdpwr1: the external WaveNode forward-power reading. "
        "Anvelina TX output: the radio's own PA forward-power telemetry."));
    connect(m_powerHoldSensor,
            QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int) {
        AppSettings& s = AppSettings::instance();
        s.setValue(QStringLiteral("tx/powerHold/sensorSource"),
                   m_powerHoldSensor->currentData().toString());
        s.save();
        if (m_model) { m_model->resetPowerHold(); }
    });
    controls->addWidget(m_powerHoldSensor, 1);
    controls->addSpacing(18);

    auto* stepLabel = new QLabel(tr("Step every"), group);
    stepLabel->setStyleSheet(QStringLiteral("color: #8fa8c0; font-size: 10px;"));
    controls->addWidget(stepLabel);

    m_powerHoldStepMs = new QSpinBox(group);
    m_powerHoldStepMs->setRange(100, 5000);
    m_powerHoldStepMs->setSingleStep(50);
    m_powerHoldStepMs->setSuffix(tr(" ms"));
    m_powerHoldStepMs->setMinimumWidth(82);
    m_powerHoldStepMs->setValue(AppSettings::instance()
                                    .value(QStringLiteral("tx/powerHold/stepMs"), 500)
                                    .toInt());
    m_powerHoldStepMs->setToolTip(tr(
        "Attack/release speed: how often the servo may take one step. "
        "Short is faster and less steady; long is slower and steadier."));
    connect(m_powerHoldStepMs, QOverload<int>::of(&QSpinBox::valueChanged),
            this, [](int value) {
        AppSettings& s = AppSettings::instance();
        s.setValue(QStringLiteral("tx/powerHold/stepMs"), value);
        s.save();
    });
    controls->addWidget(m_powerHoldStepMs);

    auto* byLabel = new QLabel(tr("by"), group);
    byLabel->setStyleSheet(QStringLiteral("color: #8fa8c0; font-size: 10px;"));
    controls->addWidget(byLabel);

    m_powerHoldStepDb = new QDoubleSpinBox(group);
    m_powerHoldStepDb->setRange(0.1, 3.0);
    m_powerHoldStepDb->setSingleStep(0.1);
    m_powerHoldStepDb->setDecimals(1);
    m_powerHoldStepDb->setSuffix(tr(" dB"));
    m_powerHoldStepDb->setMinimumWidth(82);
    m_powerHoldStepDb->setValue(AppSettings::instance()
                                    .value(QStringLiteral("tx/powerHold/stepDb"), 0.3)
                                    .toDouble());
    m_powerHoldStepDb->setToolTip(tr(
        "How far one correction step moves. Smaller is gentler; larger "
        "reaches the target sooner."));
    connect(m_powerHoldStepDb, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, [](double value) {
        AppSettings& s = AppSettings::instance();
        s.setValue(QStringLiteral("tx/powerHold/stepDb"), value);
        s.save();
    });
    controls->addWidget(m_powerHoldStepDb);
    controls->addStretch(1);
    grid->addLayout(controls, 1, 0, 1, 7);

    // Off by default: no file is written unless the operator asks for it.
    m_powerHoldTrace = new QCheckBox(tr("Bench trace to powerhold.csv"), group);
    m_powerHoldTrace->setChecked(
        AppSettings::instance().value(QStringLiteral("tx/powerHold/trace"),
                                      QStringLiteral("False")).toString()
        != QStringLiteral("False"));
    m_powerHoldTrace->setToolTip(tr(
        "Write a five-samples-a-second CSV beside the settings file while "
        "Power Hold is enabled and keyed. Off means no file is written."));
    connect(m_powerHoldTrace, &QCheckBox::toggled, this, [](bool on) {
        AppSettings& s = AppSettings::instance();
        s.setValue(QStringLiteral("tx/powerHold/trace"),
                   on ? QStringLiteral("True") : QStringLiteral("False"));
        s.save();
    });
    grid->addWidget(m_powerHoldTrace, 2, 0, 1, 4);

    auto* status = new QHBoxLayout;
    status->setSpacing(8);
    const auto addStatus = [&](const QString& name, QLabel*& value,
                               int width) {
        auto* label = new QLabel(name, group);
        label->setStyleSheet(QStringLiteral("color: #8fa8c0; font-size: 10px;"));
        status->addWidget(label);
        value = readingLabel(group);
        value->setMinimumWidth(width);
        status->addWidget(value);
    };
    addStatus(tr("Target"), m_powerHoldTarget, 64);
    status->addSpacing(18);
    addStatus(tr("Measured"), m_powerHoldMeasured, 70);
    status->addSpacing(18);
    addStatus(tr("Trim"), m_powerHoldTrim, 64);
    status->addSpacing(18);
    auto* stateLabel = new QLabel(tr("State"), group);
    stateLabel->setStyleSheet(QStringLiteral("color: #8fa8c0; font-size: 10px;"));
    status->addWidget(stateLabel);
    m_powerHoldState = detailLabel(group);
    m_powerHoldState->setMinimumWidth(96);
    status->addWidget(m_powerHoldState);
    status->addStretch(1);
    grid->addLayout(status, 3, 0, 1, 7);

    auto* note = new QLabel(tr(
        "Target follows the RF Power row in its own units (W or %). A percent "
        "row is converted with the band's PA max, or the radio's rated "
        "maximum. Sensor: WaveNode fwdpwr1 or the radio's own PA telemetry. "
        "Temporary post-chain trim only; stage guards and saved power are "
        "separate."),
        group);
    note->setWordWrap(true);
    note->setStyleSheet(QStringLiteral("color: #8fa8c0; font-size: 10px;"));
    grid->addWidget(note, 4, 0, 1, 7);

    outer->addWidget(group);
}

void AudioChainDialog::refreshPowerHoldGroup()
{
    if (m_powerHold == nullptr || m_powerHoldTarget == nullptr
        || m_powerHoldMeasured == nullptr || m_powerHoldTrim == nullptr
        || m_powerHoldState == nullptr) {
        return;
    }

    const bool on = m_powerHold->isChecked();
    const QString targetText = m_model ? m_model->powerHoldTargetText()
                                       : QString();
    const double measured = m_model ? m_model->powerHoldMeasuredWatts() : 0.0;
    const double trim = m_model ? m_model->powerHoldTrimDb() : 0.0;
    const bool fresh = m_model && m_model->powerHoldSensorFresh();
    const PowerServo::State state = m_model ? m_model->powerHoldState()
                                            : PowerServo::State::Idle;

    m_powerHoldTarget->setText(targetText.isEmpty()
                                   ? QStringLiteral("--")
                                   : targetText);
    m_powerHoldMeasured->setText(fresh
                                     ? QStringLiteral("%1 W").arg(measured, 0, 'f', 1)
                                     : QStringLiteral("--"));
    m_powerHoldTrim->setText(QStringLiteral("%1 dB").arg(trim, 0, 'f', 1));

    QString text;
    QString color;
    if (!on) {
        text = tr("off");
        color = QStringLiteral("#8fa8c0");
    } else {
        switch (state) {
        case PowerServo::State::Waiting:
            text = tr("settling");
            color = QStringLiteral("#ffcc55");
            break;
        case PowerServo::State::Holding:
            text = tr("holding");
            color = QStringLiteral("#66cc77");
            break;
        case PowerServo::State::Correcting:
            text = tr("correcting");
            color = QStringLiteral("#ffcc55");
            break;
        case PowerServo::State::AtLimit:
            text = tr("at limit");
            color = QStringLiteral("#ff7777");
            break;
        case PowerServo::State::NoSensor:
            text = tr("no sensor");
            color = QStringLiteral("#ffb36b");
            break;
        case PowerServo::State::Idle:
        default:
            if (targetText.isEmpty()) {
                text = tr("no watt target");
                color = QStringLiteral("#ffb36b");
            } else {
                text = tr("idle");
                color = QStringLiteral("#8fa8c0");
            }
            break;
        }
    }
    m_powerHoldState->setText(text);
    m_powerHoldState->setStyleSheet(
        QStringLiteral("color: %1; font-size: 10px;").arg(color));
}

void AudioChainDialog::buildStageGuardGroup(QVBoxLayout* outer)
{
    if (outer == nullptr) {
        return;
    }

    const bool txPath = m_path == Path::Tx;
    m_stageGuardGroup = new QGroupBox(tr("Stage guards"), this);
    m_stageGuardGroup->setToolTip(tr(
        "Each guard watches its own stage meter. Only the stage at or above "
        "its ceiling is trimmed, by the shared attack/release above. EQ, CFC "
        "and COMP are guardable; ALC and the leveler set their own level, so "
        "guarding them is circular and they are not offered. The operator's "
        "saved stage settings are never changed."));
    auto* grid = new QGridLayout(m_stageGuardGroup);
    grid->setContentsMargins(10, 8, 10, 8);
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(4);
    grid->setColumnStretch(0, 1);
    // Keep the reading columns from crowding into the next label.
    grid->setColumnMinimumWidth(1, 92);
    grid->setColumnMinimumWidth(2, 84);
    grid->setColumnMinimumWidth(3, 72);
    grid->setColumnMinimumWidth(4, 96);

    const QStringList headers = {
        tr("Stage"), tr("Ceiling"), tr("Meter"), tr("Trim"), tr("State"),
        txPath ? tr("Test") : QString() };
    for (int column = 0; column < headers.size(); ++column) {
        auto* label = new QLabel(headers[column], m_stageGuardGroup);
        label->setStyleSheet(QStringLiteral("color: #8fa8c0; font-size: 10px;"));
        grid->addWidget(label, 0, column);
    }

    // ALC and the leveler set their own level; a guard on them would only
    // fight their gain control. They are deliberately not offered here.
    const QStringList keys = txPath
        ? QStringList{ QStringLiteral("eq"), QStringLiteral("cfc"),
                       QStringLiteral("comp") }
        : QStringList{ QStringLiteral("eq"), QStringLiteral("panel") };
    const QStringList names = txPath
        ? QStringList{ tr("EQ"), tr("CFC"), tr("COMP/PROC") }
        : QStringList{ tr("EQ"), tr("Panel/output") };

    for (int rowIndex = 0; rowIndex < keys.size(); ++rowIndex) {
        const QString& key = keys[rowIndex];
        QString enabledKey;
        QString ceilingKey;
        if (txPath) {
            enabledKey = QStringLiteral("tx/stageGuard/%1/enabled").arg(key);
            ceilingKey = QStringLiteral("tx/stageGuard/%1/ceilingDb").arg(key);
        } else if (key == QStringLiteral("eq")) {
            // Keep the existing RX guard key so 11.28 settings carry over.
            enabledKey = QStringLiteral("rx/audioGuard");
            ceilingKey = QStringLiteral("rx/stageGuard/eq/ceilingDb");
        } else {
            enabledKey = QStringLiteral("rx/stageGuard/panel/enabled");
            ceilingKey = QStringLiteral("rx/stageGuard/panel/ceilingDb");
        }

        StageGuardRow row;
        row.key = key;

        row.enabled = new QCheckBox(names[rowIndex], m_stageGuardGroup);
        // The RX panel/output guard is DAC protection, so it starts on. Every
        // other per-stage guard starts off until the operator enables it.
        const bool panelProtected = !txPath && key == QStringLiteral("panel");
        row.enabled->setChecked(
            AppSettings::instance()
                .value(enabledKey,
                       panelProtected ? QStringLiteral("True")
                                      : QStringLiteral("False"))
                .toString()
            != QStringLiteral("False"));
        row.enabled->setToolTip(tr("Guard this stage independently."));
        if (panelProtected) {
            row.enabled->setToolTip(tr(
                "DAC protection: trims the panel/output gain when its peak "
                "reaches the ceiling. Starts on."));
        }
        connect(row.enabled, &QCheckBox::toggled, this,
                [enabledKey](bool on) {
            AppSettings& s = AppSettings::instance();
            s.setValue(enabledKey, on ? QStringLiteral("True")
                                      : QStringLiteral("False"));
            s.save();
        });
        if (!txPath && key == QStringLiteral("eq") && m_rxGuard != nullptr) {
            // The existing top "RX audio guard" checkbox is the same setting;
            // keep the two views in step.
            connect(row.enabled, &QCheckBox::toggled,
                    m_rxGuard, &QCheckBox::setChecked);
            connect(m_rxGuard, &QCheckBox::toggled,
                    row.enabled, &QCheckBox::setChecked);
        }
        grid->addWidget(row.enabled, rowIndex + 1, 0);

        row.ceiling = new QDoubleSpinBox(m_stageGuardGroup);
        row.ceiling->setRange(-24.0, 0.0);
        row.ceiling->setSingleStep(1.0);
        row.ceiling->setDecimals(0);
        row.ceiling->setSuffix(tr(" dBFS"));
        row.ceiling->setValue(AppSettings::instance()
                                  .value(ceilingKey, -3.0).toDouble());
        row.ceiling->setToolTip(tr(
            "The stage is trimmed when its own meter reaches this level."));
        connect(row.ceiling, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
                this, [ceilingKey](double value) {
            AppSettings& s = AppSettings::instance();
            s.setValue(ceilingKey, value);
            s.save();
        });
        grid->addWidget(row.ceiling, rowIndex + 1, 1);

        row.meter = readingLabel(m_stageGuardGroup);
        row.meter->setMinimumWidth(76);
        grid->addWidget(row.meter, rowIndex + 1, 2);

        row.trim = readingLabel(m_stageGuardGroup);
        row.trim->setMinimumWidth(54);
        grid->addWidget(row.trim, rowIndex + 1, 3);

        row.state = detailLabel(m_stageGuardGroup);
        row.state->setMinimumWidth(78);
        grid->addWidget(row.state, rowIndex + 1, 4);

        if (txPath) {
            row.test = new QPushButton(tr("Test"), m_stageGuardGroup);
            row.test->setFixedWidth(52);
            row.test->setToolTip(tr(
                "Apply a temporary -6 dB trim to this stage for 3 seconds."));
            connect(row.test, &QPushButton::clicked, this, [this, key]() {
                if (!m_model) { return; }
                TxChannel* tx = m_model->txChannel();
                if (tx == nullptr) { return; }
                tx->setStageGuardTestTrim(txGuardStageForKey(key), -6.0, 3000);
            });
            grid->addWidget(row.test, rowIndex + 1, 5);
        } else {
            auto* live = new QLabel(tr("live"), m_stageGuardGroup);
            live->setStyleSheet(QStringLiteral("color: #8fa8c0; font-size: 10px;"));
            grid->addWidget(live, rowIndex + 1, 5);
        }

        m_stageGuardRows.append(row);
    }

    auto* footer = new QHBoxLayout;
    auto* note = new QLabel(
        txPath
            ? tr("Only stages over their ceiling move. "
                 "Shared attack/release is above.")
            : tr("Only stages over their ceiling move. "
                 "The RX applet shows the live guard outline."),
        m_stageGuardGroup);
    note->setStyleSheet(QStringLiteral("color: #8fa8c0; font-size: 10px;"));
    footer->addWidget(note, 1);
    auto* reset = new QPushButton(tr("Reset stage trims"), m_stageGuardGroup);
    reset->setToolTip(tr("Release every per-stage guard trim now."));
    connect(reset, &QPushButton::clicked, this, [this]() {
        if (!m_model) { return; }
        if (m_path == Path::Tx) {
            if (TxChannel* tx = m_model->txChannel()) {
                tx->resetStageGuards();
            }
            return;
        }
        SliceModel* slice = m_model->activeSlice();
        if (!slice) { return; }
        if (RxChannel* rx = m_model->rxChannelForSlice(slice->sliceIndex())) {
            rx->setEqPreampTrimDb(0.0);
        }
        m_model->setRxPanelGuardTrimDb(slice->sliceIndex(), 0.0);
    });
    footer->addWidget(reset);
    grid->addLayout(footer, keys.size() + 1, 0, 1, 6);

    auto* guardNote = new QLabel(tr(
        "Protective only: leave these off unless a stage is genuinely "
        "running away."), m_stageGuardGroup);
    guardNote->setWordWrap(true);
    guardNote->setStyleSheet(QStringLiteral("color: #8fa8c0; font-size: 10px;"));
    grid->addWidget(guardNote, keys.size() + 2, 0, 1, 6);

    outer->addWidget(m_stageGuardGroup);
}

void AudioChainDialog::refreshStageGuardGroup()
{
    if (m_stageGuardGroup == nullptr || m_stageGuardRows.isEmpty()) {
        return;
    }

    if (m_path == Path::Tx) {
        TxChannel* tx = m_model ? m_model->txChannel() : nullptr;
        for (const StageGuardRow& row : m_stageGuardRows) {
            if (row.meter == nullptr || row.trim == nullptr || row.state == nullptr) {
                continue;
            }
            if (tx == nullptr) {
                row.meter->setText(QStringLiteral("--"));
                row.trim->setText(QStringLiteral("--"));
                row.state->setText(tr("no channel"));
                if (row.test) { row.test->setEnabled(false); }
                continue;
            }
            if (row.test) { row.test->setEnabled(true); }

            const auto stage = txGuardStageForKey(row.key);
            const double meter = tx->stageGuardMeterDb(stage);
            const double trim = tx->stageGuardTrimDb(stage);
            const bool hot = tx->stageGuardHot(stage);

            row.meter->setText(std::isfinite(meter) && meter > -200.0
                                   ? QStringLiteral("%1 dBFS").arg(meter, 0, 'f', 1)
                                   : QStringLiteral("--"));
            row.trim->setText(trim < -0.5
                                  ? QStringLiteral("%1 dB").arg(trim, 0, 'f', 0)
                                  : QStringLiteral("0 dB"));

            QString stateText;
            QString color;
            if (trim < -0.5 && hot) {
                stateText = tr("correcting");
                color = QStringLiteral("#ff7777");
            } else if (trim < -0.5) {
                stateText = tr("holding");
                color = QStringLiteral("#66cc77");
            } else if (hot) {
                stateText = tr("over ceiling");
                color = QStringLiteral("#ffcc55");
            } else {
                stateText = tr("idle");
                color = QStringLiteral("#8fa8c0");
            }
            row.state->setText(stateText);
            row.state->setStyleSheet(
                QStringLiteral("color: %1; font-size: 10px;").arg(color));
        }
        return;
    }

    SliceModel* slice = m_model ? m_model->activeSlice() : nullptr;
    RxChannel* rx = slice
        ? m_model->rxChannelForSlice(slice->sliceIndex()) : nullptr;
    const int index = slice ? slice->sliceIndex() : -1;
    const bool eqOn = m_model && m_model->rxEqModel().rxEqEnabled()
                      && !m_model->transmitModel().txAudioCheckEnabled();
    // WD5Y overlay: the panel/output guard starts on (panel DAC protection),
    // the same default as its checkbox and the RX guard poll.
    const bool panelOn =
        AppSettings::instance().value(QStringLiteral("rx/stageGuard/panel/enabled"),
                                      QStringLiteral("True")).toString()
        != QStringLiteral("False");

    for (const StageGuardRow& row : m_stageGuardRows) {
        if (row.meter == nullptr || row.trim == nullptr || row.state == nullptr) {
            continue;
        }
        if (rx == nullptr || slice == nullptr) {
            row.meter->setText(QStringLiteral("--"));
            row.trim->setText(QStringLiteral("--"));
            row.state->setText(tr("no receiver"));
            continue;
        }

        double meter = -400.0;
        double trim = 0.0;
        bool on = true;
        if (row.key == QStringLiteral("eq")) {
            const double peak = m_model->sliceRxAudioPeak(index);
            meter = peak > 1.0e-7 ? 20.0 * std::log10(peak) : -120.0;
            trim = rx->eqPreampTrimDb();
            on = eqOn;
        } else {
            const double peak = m_model->sliceRxPanelPeak(index);
            meter = peak > 1.0e-7 ? 20.0 * std::log10(peak) : -120.0;
            trim = m_model->rxPanelGuardTrimDb(index);
            on = panelOn;
        }

        row.meter->setText(std::isfinite(meter) && meter > -200.0
                               ? QStringLiteral("%1 dBFS").arg(meter, 0, 'f', 1)
                               : QStringLiteral("--"));
        row.trim->setText(trim < -0.5
                              ? QStringLiteral("%1 dB").arg(trim, 0, 'f', 0)
                              : QStringLiteral("0 dB"));

        QString stateText;
        QString color;
        if (!on) {
            stateText = tr("off");
            color = QStringLiteral("#8fa8c0");
        } else if (trim < -0.5) {
            stateText = tr("trimming");
            color = QStringLiteral("#66cc77");
        } else {
            stateText = tr("idle");
            color = QStringLiteral("#8fa8c0");
        }
        row.state->setText(stateText);
        row.state->setStyleSheet(
            QStringLiteral("color: %1; font-size: 10px;").arg(color));
    }
}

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
        row.reading->setText(QStringLiteral("—"));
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
        const double comp = tx ? tx->getCompMeter() : none;
        const double alc = tx ? tx->getAlcMeter() : none;
        const double out = tx ? tx->txMeter(TxMeterType::OutPeak) : none;

        setRow(0, tx != nullptr, mic,
               tr("Mic gain %1 dB").arg(tm.micGainDb()));
        setRow(1, tx != nullptr, eq, tm.txEqEnabled() ? tr("on") : tr("off"));
        setRow(2, tx != nullptr, lvlr, tm.txLevelerOn()
               ? tr("on, %1 dB").arg(tm.txLevelerMaxGain())
               : tr("off"));
        setRow(3, tx != nullptr, cfc, tm.cfcEnabled() ? tr("on") : tr("off"));
        setRow(4, tx != nullptr, comp, tm.cpdrOn()
               ? tr("on, level %1 dB").arg(tm.cpdrLevelDb())
               : tr("off"));
        setRow(5, false, none, tr("always in line"));
        setRow(6, tx != nullptr, alc, tr("always on"));
        QString outDetail = out >= -0.5 ? tr("post-ALC — CLIP") : tr("post-ALC");
        if (tx != nullptr && tx->autoDriveTrimDb() < -0.1) {
            outDetail += tr(" · GUARD %1 dB")
                             .arg(int(std::lround(tx->autoDriveTrimDb())));
        }
        setRow(7, tx != nullptr, out, outDetail);
        setRow(8, false, none, tr("MON is a TX tap"));
        if (m_driveGuard) {
            const double trim = tx != nullptr ? tx->autoDriveTrimDb() : 0.0;
            const QString guardText = trim < -0.5
                ? tr("Drive guard (trimming %1 dB)")
                      .arg(int(std::lround(trim)))
                : tr("Drive guard (trim input on overdrive)");
            if (m_driveGuard->text() != guardText) {
                m_driveGuard->setText(guardText);
            }
        }
        refreshPowerHoldGroup();
        refreshStageGuardGroup();
        return;
    }

    SliceModel* slice = m_model->activeSlice();
    RxChannel* rx = slice ? m_model->rxChannelForSlice(slice->sliceIndex()) : nullptr;
    if (rx && !rx->rxProbesEnabled()) { rx->setRxProbesEnabled(true); }

    if (m_rxEqPlacement) {
        QSignalBlocker block(m_rxEqPlacement);
        const int index = m_rxEqPlacement->findData(m_model->rxEqModel().rxEqPosition());
        if (index >= 0 && index != m_rxEqPlacement->currentIndex()) {
            m_rxEqPlacement->setCurrentIndex(index);
        }
        if (m_rxEqPlacementNote) {
            m_rxEqPlacementNote->setText(rx && rx->eqPositionPending()
                ? tr("queued — applies at next key") : tr("applied"));
        }
    }
    NrPosition nrPosition = NrPosition::PostAgc;
    bool nrPositionKnown = false;
    if (m_nrPlacement) {
        QSignalBlocker block(m_nrPlacement);
        NrPosition position = NrPosition::PostAgc;
        bool supported = slice != nullptr;
        if (slice) {
            switch (slice->activeNr()) {
            case NrSlot::NR1: position = slice->nr1Position(); break;
            case NrSlot::NR2: position = slice->nr2Position(); break;
            case NrSlot::NR3: position = slice->nr3Position(); break;
            default: supported = false; break;
            }
        }
        m_nrPlacement->setEnabled(supported);
        if (supported) {
            nrPosition = position;
            nrPositionKnown = true;
            const int index = m_nrPlacement->findData(static_cast<int>(position));
            if (index >= 0 && index != m_nrPlacement->currentIndex()) {
                m_nrPlacement->setCurrentIndex(index);
            }
        }
    }

    const double rxGuard = rx ? rx->eqPreampTrimDb() : 0.0;
    if (m_rxGuard) {
        const QString guardText = rxGuard < -0.5
            ? tr("RX audio guard (trimming %1 dB)").arg(int(std::lround(rxGuard)))
            : tr("RX audio guard (trim EQ on overdrive)");
        if (m_rxGuard->text() != guardText) { m_rxGuard->setText(guardText); }
    }

    const auto probe = [rx](int index) {
        return rx ? rx->rxProbeDb(index) : -400.0;    };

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

    const bool snbOn = slice && slice->snbEnabled();
    const bool anfOn = slice && slice->anfEnabled();
    const bool nrOn = slice && slice->activeNr() != NrSlot::Off;
    const bool apfOn = rx && rx->apfEnabled();

    setRow(0, false, -400.0, tr("see DSP controls"));
    setRow(1, false, -400.0, tr("see DSP controls"));
    setRow(2, rx != nullptr && snbOn, probe(0),
           snbOn ? tr("on") : tr("off"));
    setRow(3, rx != nullptr && anfOn, probe(1),
           anfOn ? tr("on") : tr("off"));
    setRow(4, rx != nullptr, probe(1), tr("pre-AGC"));
    const double agcApplied = probe(3) - probe(1);
    setRow(5, rx != nullptr, probe(3),
           [&]() {
               QString detail = (probe(3) < -200.0 || probe(1) < -200.0)
                   ? tr("gain —")
                   : tr("gain %1%2 dB")
                         .arg(agcApplied >= 0.0 ? QStringLiteral("+")
                                                : QString())
                         .arg(agcApplied, 0, 'f', 1);
                if (slice && slice->autoAgcEnabled()) {
                    if (slice->stationAutoAgcNoiseFloorValid()) {
                        const int floor = int(std::lround(slice->stationAutoAgcNoiseFloorDbm()));
                        const int cal = int(std::lround(slice->autoAgcFloorCalDb()));
                        const int off = int(std::lround(slice->autoAgcOffset()));
                        detail += tr(" · NF %1 dB · cal %2%3 · offset %4%5")
                                      .arg(floor)
                                      .arg(cal >= 0 ? QStringLiteral("+") : QString())
                                      .arg(cal)
                                      .arg(off >= 0 ? QStringLiteral("+") : QString())
                                      .arg(off);
                    } else {
                        detail += tr(" · NF awaiting");
                    }
                }
               if (rx) {
                   detail += tr(" · top %1 dB")
                       .arg(rx->readBackAgcTop(), 0, 'f', 0);
               }
               return detail;
           }());
    setRow(6, rx != nullptr && nrOn, probe(4),
           nrOn ? nrName(slice->activeNr())
                      + (nrPositionKnown && nrPosition == NrPosition::PreAgc
                             ? tr(" (pre-AGC)")
                             : tr(" (post-AGC)"))
                : tr("off"));
    setRow(7, rx != nullptr, probe(5), tr("post-AGC"));
    setRow(8, rx != nullptr, probe(6),
           [&]() {
               QString detail = m_model->rxEqModel().rxEqEnabled()
                   ? (m_model->rxEqModel().rxEqPosition() == 0
                          ? tr("on, pre-AGC")
                          : tr("on, post-AGC"))
                   : tr("off");
               if (rxGuard < -0.1) {
                   detail += tr(" · GUARD %1 dB")
                                 .arg(int(std::lround(rxGuard)));
               }
               return detail;
           }());
    setRow(9, rx != nullptr && apfOn, probe(7),
           apfOn ? tr("on") : tr("off"));
    setRow(10, false, -400.0, tr("not exposed yet"));
    setRow(11, false, -400.0, tr("slice AF"));
    setRow(12, false, -400.0, tr("master"));
    setRow(13, rx != nullptr, probe(8), tr("post-resampler"));
    refreshStageGuardGroup();
}

} // namespace NereusSDR
