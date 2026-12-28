// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original.
// =================================================================
// src/gui/applets/TxStageLights.cpp  (NereusSDR)
// =================================================================
// Modification history (NereusSDR):
//   2026-12-27 - A stage with no reading is a dash.
//                 J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-25 - Written. The idea is Joe Torrey's (WD5Y); the look is the
//                 maintainer's approved mockup. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
// =================================================================
#include "TxStageLights.h"

#include "AudioToolsDialog.h"
#include "gui/styles/WorkspacePreview.h"
#include "models/AudioTools.h"
#include "models/RadioModel.h"
#include "models/TransmitModel.h"

#include <QAbstractButton>
#include <QHBoxLayout>
#include <QPainter>

#include <algorithm>
#include <cmath>
#include <limits>

namespace NereusSDR {

namespace {

constexpr double kNoReading = std::numeric_limits<double>::quiet_NaN();

struct Stage {
    const char* shortName;
    const char* name;
    AudioChainTxReading reading;
};
constexpr std::array<Stage, TxStageLights::kStages> kStageList{{
    {"LEV", QT_TRANSLATE_NOOP("TxStageLights", "Leveler"), AudioChainTxReading::Leveler},
    {"EQ", QT_TRANSLATE_NOOP("TxStageLights", "EQ"), AudioChainTxReading::Eq},
    {"CFC", QT_TRANSLATE_NOOP("TxStageLights", "CFC"), AudioChainTxReading::Cfc},
    {"COMP", QT_TRANSLATE_NOOP("TxStageLights", "Compressor"), AudioChainTxReading::Compressor},
    {"ALC", QT_TRANSLATE_NOOP("TxStageLights", "ALC"), AudioChainTxReading::Alc},
}};

// The approved mockup's sizes, in logical pixels.
constexpr int kCellGap = 2;
constexpr int kNameHeight = 12;
constexpr int kBarHeight = 5;
constexpr int kNamePixels = 9;
constexpr qreal kNameSpacing = 0.4;
// The bar runs from here to 0 dBFS, and a working stage always shows a sliver.
constexpr double kBarFloorDb = -50.0;
constexpr double kBarLeast = 0.04;

} // namespace

class TxStageLight final : public QAbstractButton {
public:
    TxStageLight(const Stage& stage, QWidget* parent) : QAbstractButton(parent), m_stage(stage)
    {
        setObjectName(QStringLiteral("TxStageLight_") + QLatin1String(stage.shortName));
        setFocusPolicy(Qt::TabFocus);
        setCursor(Qt::PointingHandCursor);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        setFixedHeight(kNameHeight + kBarHeight);
        setAccessibleName(TxStageLights::tr("%1 light").arg(TxStageLights::tr(stage.name)));
    }

    const Stage& stage() const { return m_stage; }
    TxStageLights::State state() const { return m_state; }

    void show(TxStageLights::State state, double db)
    {
        const double fill = state == TxStageLights::State::Over ? 1.0
            : state == TxStageLights::State::Level
                ? std::clamp((db - kBarFloorDb) / -kBarFloorDb, kBarLeast, 1.0) : 0.0;
        if (state == m_state && fill == m_fill) { return; }
        m_state = state;
        m_fill = fill;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        using State = TxStageLights::State;
        using WorkspacePreview::roleColour;
        const bool off = m_state == State::Off;
        const bool over = m_state == State::Over;
        QPainter p(this);

        QFont nameFont = font();
        nameFont.setPixelSize(WorkspacePreview::readableTextPixelSize(kNamePixels));
        nameFont.setWeight(QFont::DemiBold);
        nameFont.setLetterSpacing(QFont::AbsoluteSpacing, kNameSpacing);
        p.setFont(nameFont);
        // Red text and the red bar are the mockup's: no role is as bright.
        p.setPen(over ? QColor(0xff, 0xb4, 0xab)
                 : off ? roleColour(QColor(0x6b, 0x6b, 0x72), "text-scale")
                       : roleColour(QColor(0xc9, 0xc9, 0xce), "text"));
        const QString shown = QLatin1String(m_stage.shortName) + (over ? QStringLiteral(" !") : QString());
        p.drawText(QRect(0, 0, width(), kNameHeight), Qt::AlignCenter, shown);

        p.setRenderHint(QPainter::Antialiasing);
        const QRectF track = QRectF(0, kNameHeight, width(), kBarHeight).adjusted(0.5, 0.5, -0.5, -0.5);
        if (off) {
            QPen dashed(roleColour(QColor(0x3a, 0x3b, 0x41), "border-muted"), 1.0);
            dashed.setDashPattern({3.0, 3.0});
            p.setPen(dashed);
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(track, 2, 2);
        } else {
            const QColor red(0xe0, 0x48, 0x3d);
            p.setPen(QPen(over ? red : roleColour(QColor(0x30, 0x31, 0x37), "border"), 1.0));
            p.setBrush(roleColour(QColor(0x1d, 0x1e, 0x22), "groove"));
            p.drawRoundedRect(track, 2, 2);
            if (m_fill > 0.0) {
                QRectF fill = track.adjusted(0.5, 0.5, -0.5, -0.5);
                fill.setWidth(fill.width() * m_fill);
                p.fillRect(fill, over ? red : roleColour(QColor(0x43, 0xa8, 0x75), "live"));
            }
        }
        if (hasFocus()) {
            p.setPen(QPen(roleColour(QColor(0x00, 0xb4, 0xd8), "accent"), 1.0));
            p.setBrush(Qt::NoBrush);
            p.drawRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5));
        }
    }

private:
    Stage m_stage;
    TxStageLights::State m_state{TxStageLights::State::Idle};
    double m_fill{0.0};
};

TxStageLights::TxStageLights(RadioModel* model, QWidget* parent)
    : QWidget(parent)
    , m_model(model)
    , m_tools(model ? model->findChild<AudioTools*>() : nullptr)
{
    setObjectName(QStringLiteral("TxStageLights"));
    setAccessibleName(tr("Audio stage lights"));
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(kCellGap);
    for (int i = 0; i < kStages; ++i) {
        m_lights[i] = new TxStageLight(kStageList[i], this);
        connect(m_lights[i], &QAbstractButton::clicked, this, &TxStageLights::clicked);
        row->addWidget(m_lights[i], 1);
    }
    m_db.fill(kNoReading);
    m_timer.setInterval(kAudioChainPollMs);
    connect(&m_timer, &QTimer::timeout, this, &TxStageLights::poll);
    if (m_model) {
        TransmitModel& tx = m_model->transmitModel();
        connect(&tx, &TransmitModel::txLevelerOnChanged, this, &TxStageLights::refresh);
        connect(&tx, &TransmitModel::txEqEnabledChanged, this, &TxStageLights::refresh);
        connect(&tx, &TransmitModel::cfcEnabledChanged, this, &TxStageLights::refresh);
        connect(&tx, &TransmitModel::cpdrOnChanged, this, &TxStageLights::refresh);
        connect(m_model, &RadioModel::transmitHolderChanged, this, [this] {
            if (m_model->ownsLocalDsp() && !m_model->otherDeviceHoldsRefusal().isEmpty()) { clearLevels(); }
        });
    }
    if (m_tools) {
        connect(m_tools, &AudioTools::audioFrame, this,
                [this](int channel, const QVector<float>&, int, const QVector<double>& levels) {
            if (channel != kAudioChainTx || levels.size() != kAudioChainTxReadings || !isVisible()
                || !m_unavailable.isEmpty()) { return; }
            m_fresh.start();
            for (int i = 0; i < kStages; ++i) { m_db[i] = levels.at(int(kStageList[i].reading)); }
            refresh();
        });
    }
    refresh();
}

void TxStageLights::setUnavailableReason(const QString& reason)
{
    if (reason == m_unavailable) { return; }
    m_unavailable = reason;
    clearLevels();
}

TxStageLights::State TxStageLights::stateForTest(int stage) const
{
    return m_lights.at(stage)->state();
}

QString TxStageLights::textForTest(int stage) const
{
    return m_lights.at(stage)->toolTip();
}

void TxStageLights::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    m_timer.start();
}

void TxStageLights::hideEvent(QHideEvent* event)
{
    // Hidden, the lights ask for nothing.
    m_timer.stop();
    clearLevels();
    QWidget::hideEvent(event);
}

void TxStageLights::poll()
{
    if (!m_model || !m_tools || !m_unavailable.isEmpty()) { return; }
    if (m_fresh.isValid() && m_fresh.elapsed() > kAudioChainFreshMs) { clearLevels(); }
    // Only a transmission, or the microphone check, has readings.
    if (m_model->isTransmitting() || m_tools->checking()) {
        m_tools->requestFrame(kAudioChainTx, false, true);
    }
}

void TxStageLights::clearLevels()
{
    m_fresh.invalidate();
    m_db.fill(kNoReading);
    refresh();
}

void TxStageLights::refresh()
{
    for (int i = 0; i < kStages; ++i) {
        TxStageLight* light = m_lights[i];
        const QString name = tr(kStageList[i].name);
        const double db = m_db[i];
        State state = State::Idle;
        QString words;
        if (!m_unavailable.isEmpty()) {
            words = m_unavailable;
        } else if (m_model && audioChainTxBypassed(m_model->transmitModel(), kStageList[i].reading)) {
            state = State::Off;
            words = tr("%1: bypassed").arg(name);
        } else if (db <= kAudioChainNoReadingDb) {
            words = tr("%1: --").arg(name);
        } else if (std::isfinite(db)) {
            state = db >= kAudioChainOverDb ? State::Over : State::Level;
            words = (state == State::Over ? tr("%1: %2 dBFS, OVER") : tr("%1: %2 dBFS"))
                        .arg(name).arg(db, 0, 'f', 1);
        } else {
            words = m_model && m_model->isTransmitting() ? tr("%1: no fresh reading").arg(name)
                                                         : tr("%1: idle").arg(name);
        }
        light->show(state, db);
        light->setAccessibleDescription(words);
        if (m_unavailable.isEmpty()) { words += QLatin1Char('\n') + tr("Click to open Audio Chain."); }
        light->setToolTip(words);
    }
}

} // namespace NereusSDR
