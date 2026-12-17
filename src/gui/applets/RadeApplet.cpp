// SPDX-License-Identifier: GPL-2.0-or-later
//
// NereusSDR - RadeApplet implementation (Phase 3R Task L2).
//
// NereusSDR-native applet; see RadeApplet.h for full design notes.
//
// Modification history (NereusSDR):
//   2026-12-17 - RADE desktop and Reporter updates. J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-05-11 - Created for Phase 3R Task L2 by J.J. Boyd (KG4VCF),
//                with AI-assisted implementation via Anthropic Claude
//                Code.
//   2026-09-23 - R-R3-21: the profile combo follows the negotiated
//                transmit permission; on a remote-station model Reset
//                vocoder is unavailable with the same reason and the
//                applet never looks up this window's own DSP. J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-25 - R-R3-49 (parity Task 3): in a remote window the profile
//                combo picks the Core's profiles and Reset vocoder resets
//                the Core's RADE transmit vocoder (rade.resetVocoder),
//                both following setTxProfilePermitted. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-10-05 - Reset the Qt 6.11.0 Cocoa popup model before replacing
//                mirrored profiles, invalidating expired accessible cells.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-15  J.J. Boyd (KG4VCF): rows change after a real model reset
//               (resetItemsBeforeRowChange), so accessibility cannot read a
//               deleted cell. AI-assisted via Anthropic Claude Code.
//   2026-12-17 - Follow the active profile and per-slice decoder status.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.

#include "RadeApplet.h"

#include "gui/QtCocoaAccessibleTableCache.h"
#include "core/MicProfileManager.h"
#include "core/RadeChannel.h"
#include "core/WdspEngine.h"
#include "core/WdspTypes.h"
#include "core/session/IStationLink.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStandardItemModel>
#include <QVariant>
#include <QVBoxLayout>

#include <cmath>

namespace NereusSDR {

namespace {

// RADE accent purple. Matches the L3 mode-menu / VFO chip colour for
// visual consistency across the RADE surface.
constexpr const char* kRadePurple = "#a78bfa";

// Threshold above which the codec is considered "good copy" (green).
// Below this, marginal (yellow). Same threshold as VfoWidget L1.
constexpr double kGoodSnrDb = 5.0;

// Format a numeric SNR as "+N dB" / "-N dB" (integer-rounded, single sign).
// NaN -> placeholder dashes.
QString formatSnr(double db)
{
    if (qIsNaN(db)) {
        return QStringLiteral(" -   - ");
    }
    return QString::asprintf("%+d dB", static_cast<int>(std::lround(db)));
}

QString snrColour(double db)
{
    if (qIsNaN(db)) {
        return QStringLiteral("#7a8088");
    }
    return (db < kGoodSnrDb) ? QStringLiteral("#e6c200")
                             : QStringLiteral("#4caf50");
}

}  // namespace

RadeApplet::RadeApplet(RadioModel* model, QWidget* parent)
    : AppletWidget(model, parent)
{
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    buildUI();
    wireSignals();
    // R-R3-21: a remote-station model starts with transmit denied until
    // the station grants it, as the TX applet and the VFO flag do.
    if (isRemoteModel()) {
        setTransmitPermitted(false);
        setTxProfilePermitted(false);
    }
    syncFromModel();
}

bool RadeApplet::isRemoteModel() const
{
    return m_model && !m_model->ownsLocalDsp();
}

void RadeApplet::buildUI()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Do NOT add appletTitleBar() here — AppletPanelWidget::wrapWithTitleBar
    // already prepends a host-side title bar from appletTitle(). Adding our
    // own here results in a double header. Same fix in PureSignalApplet.

    auto* body = new QWidget(this);
    body->setStyleSheet(
        QStringLiteral("QWidget { background: #0a0a18; color: #c8d8e8; }"));
    auto* bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(8, 8, 8, 8);
    bodyLayout->setSpacing(6);

    // Row 1: profile combo
    {
        auto* row = new QHBoxLayout();
        row->setSpacing(6);
        auto* lbl = new QLabel(QStringLiteral("Profile"), body);
        lbl->setStyleSheet(QStringLiteral("color: #8aa8c0; font-size: 11px;"));
        lbl->setFixedWidth(62);
        m_profileCombo = new QComboBox(body);
        m_profileCombo->setStyleSheet(QStringLiteral(
            "QComboBox { background: #1a2a3a; color: #c8d8e8; "
            "border: 1px solid #304050; border-radius: 2px; "
            "padding: 2px 4px; font-size: 11px; }"));
        row->addWidget(lbl);
        row->addWidget(m_profileCombo, 1);
        bodyLayout->addLayout(row);
    }

    // Row 2: sync indicator + SNR readout
    {
        auto* row = new QHBoxLayout();
        row->setSpacing(6);

        m_syncIndicator = new QLabel(body);
        m_syncIndicator->setFixedSize(12, 12);
        m_syncIndicator->setStyleSheet(QStringLiteral(
            "QLabel { background: #7a8088; border-radius: 6px; }"));

        auto* syncLbl = new QLabel(QStringLiteral("Sync"), body);
        syncLbl->setStyleSheet(QStringLiteral(
            "color: #8aa8c0; font-size: 11px;"));

        m_snrLabel = new QLabel(QStringLiteral(" -   - "), body);
        m_snrLabel->setStyleSheet(QStringLiteral(
            "QLabel { color: #7a8088; font-size: 11px; "
            "font-weight: bold; background: transparent; }"));
        m_snrLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

        row->addWidget(m_syncIndicator);
        row->addWidget(syncLbl);
        row->addStretch(1);
        row->addWidget(m_snrLabel);
        bodyLayout->addLayout(row);
    }

    // Row 3: freq offset readout
    {
        auto* row = new QHBoxLayout();
        row->setSpacing(6);
        auto* lbl = new QLabel(QStringLiteral("Offset"), body);
        lbl->setStyleSheet(QStringLiteral("color: #8aa8c0; font-size: 11px;"));
        lbl->setFixedWidth(62);
        m_freqOffsetLabel = new QLabel(QStringLiteral("0 Hz"), body);
        m_freqOffsetLabel->setStyleSheet(QStringLiteral(
            "QLabel { color: #c8d8e8; font-size: 11px; "
            "font-weight: bold; background: transparent; }"));
        m_freqOffsetLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        row->addWidget(lbl);
        row->addStretch(1);
        row->addWidget(m_freqOffsetLabel);
        bodyLayout->addLayout(row);
    }

    // Row 4: last decoded
    {
        auto* row = new QHBoxLayout();
        row->setSpacing(6);
        auto* lbl = new QLabel(QStringLiteral("Last RX"), body);
        lbl->setStyleSheet(QStringLiteral("color: #8aa8c0; font-size: 11px;"));
        lbl->setFixedWidth(62);
        m_lastDecodedLabel = new QLabel(QStringLiteral("--"), body);
        m_lastDecodedLabel->setTextFormat(Qt::PlainText);
        m_lastDecodedLabel->setStyleSheet(QStringLiteral(
            "QLabel { color: %1; font-size: 11px; "
            "font-weight: bold; background: transparent; }")
                .arg(QString::fromLatin1(kRadePurple)));
        m_lastDecodedLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_lastDecodedLabel->setMinimumWidth(120);
        row->addWidget(lbl);
        row->addStretch(1);
        row->addWidget(m_lastDecodedLabel);
        bodyLayout->addLayout(row);
    }

    // Row 5: reset vocoder button
    {
        auto* row = new QHBoxLayout();
        row->setSpacing(6);
        m_resetButton = new QPushButton(QStringLiteral("Reset vocoder"), body);
        m_resetButton->setStyleSheet(QStringLiteral(
            "QPushButton { background: #1a2a3a; color: #c8d8e8; "
            "border: 1px solid #304050; border-radius: 2px; "
            "padding: 4px 10px; font-size: 11px; font-weight: bold; }"
            "QPushButton:hover { border: 1px solid %1; }"
            "QPushButton:pressed { background: #2a3a4a; }"
            "QPushButton:disabled { background: #1a1a2a; "
            "color: #556070; border: 1px solid #2a3040; }")
                .arg(QString::fromLatin1(kRadePurple)));
        row->addStretch(1);
        auto* analog = new QPushButton(tr("Analog"), body);
        analog->setObjectName(QStringLiteral("radeAnalogMonitor"));
        analog->setToolTip(tr("Switch to SSB on this passband. Return to RADE from the Mode menu."));
        connect(analog, &QPushButton::clicked, this, &RadeApplet::analogMonitorRequested);
        row->addWidget(analog);
        row->addWidget(m_resetButton);
        row->addStretch(1);
        bodyLayout->addLayout(row);
    }

    // Keep existing controls stationary when a suggestion appears.
    auto* suggestion = new QHBoxLayout();
    m_switchVersion = new QPushButton(body);
    m_switchVersion->setObjectName(QStringLiteral("radeSwitchVersion"));
    m_switchVersion->setAutoDefault(false);
    m_switchVersion->setToolTip(tr("Change the slice’s RADE version for receive and transmit. "
                                   "The dial and sideband stay the same."));
    m_dismissVersion = new QPushButton(tr("Dismiss"), body);
    m_dismissVersion->setObjectName(QStringLiteral("radeDismissVersion"));
    m_dismissVersion->setAutoDefault(false);
    m_switchVersion->hide();
    m_dismissVersion->hide();
    suggestion->addWidget(m_switchVersion, 1);
    suggestion->addWidget(m_dismissVersion);
    bodyLayout->addLayout(suggestion);
    connect(m_switchVersion, &QPushButton::clicked, this, &RadeApplet::acceptVersionHint);
    connect(m_dismissVersion, &QPushButton::clicked, this, [this] {
        m_dismissedHint = m_visibleHint;
        refreshVersionHint();
    });

    root->addWidget(body);
}

void RadeApplet::wireSignals()
{
    if (!m_model) {
        return;
    }

    // Subscribe to the RadioModel-level signals (I5 plus the L2
    // freqOffset extension). The applet does NOT subscribe to the
    // per-channel RadeChannel signals directly so that a J3 channel
    // teardown/rebuild does not require any rewire here.
    connect(m_model, &RadioModel::radeSyncChanged,
            this,    &RadeApplet::onSyncChanged);
    connect(m_model, &RadioModel::radeSnrChanged,
            this,    &RadeApplet::onSnrChanged);
    connect(m_model, &RadioModel::radeFreqOffsetChanged,
            this,    &RadeApplet::onFreqOffsetChanged);

    // The global decode log has no slice ID. The slice carries the
    // authoritative last callsign on both a local and a remote Core.
    connect(m_model, &RadioModel::activeSliceIdChanged, this, &RadeApplet::bindReceiver);
    connect(m_model, &RadioModel::transmittingChanged, this, &RadeApplet::refreshVersionHint);
    connect(m_model, &RadioModel::connectionStateChanged, this, &RadeApplet::refreshVersionHint);
    connect(m_model, &RadioModel::radeV2AvailabilityChanged, this, &RadeApplet::refreshVersionHint);
    bindReceiver();

    // Profile combo: populate from MicProfileManager and wire activated.
    if (auto* mgr = m_model->micProfileManager()) {
        connect(m_profileCombo, &QComboBox::textActivated,
                this,           &RadeApplet::onProfileComboActivated);
        connect(mgr, &MicProfileManager::activeProfileChanged,
                this, &RadeApplet::onActiveProfileChanged);
        connect(mgr, &MicProfileManager::profileListChanged,
                this, [this]() { syncFromModel(); });
    }

    connect(m_resetButton, &QPushButton::clicked,
            this,          &RadeApplet::onResetVocoderClicked);
}

void RadeApplet::syncFromModel()
{
    if (!m_model || !m_profileCombo) {
        return;
    }
    auto* mgr = m_model->micProfileManager();
    if (!mgr) {
        return;
    }

    // Repopulate combo from the live profile list.
    QSignalBlocker block(m_profileCombo);
    resetItemsBeforeRowChange(m_profileCombo);
    m_profileCombo->clear();
    const QStringList names = mgr->profileNames();
    for (const QString& name : names) {
        m_profileCombo->addItem(name);
    }

    // Listing a factory preset does not mean it is the live TX profile.
    m_profileCombo->setCurrentIndex(m_profileCombo->findText(mgr->activeProfileName()));
    updateTransmitControlAvailability();
}

void RadeApplet::bindReceiver()
{
    for (const auto& connection : m_receiverConnections) {
        disconnect(connection);
    }
    m_receiverConnections.clear();
    m_dismissedHint.clear();
    m_visibleHint.clear();
    m_switchVersion->setDown(false);
    m_boundReceiver = m_model->activeSlice();
    if (SliceModel* slice = m_boundReceiver.data()) {
        m_receiverConnections = {
            connect(slice, &SliceModel::lastRadeRxCallsignChanged, this, &RadeApplet::refreshLastCallsign),
            connect(slice, &SliceModel::dspModeChanged, this, &RadeApplet::refreshReceiver),
            connect(slice, &SliceModel::radeVersionHintChanged, this, &RadeApplet::refreshVersionHint),
            connect(slice, &SliceModel::frequencyChanged, this, &RadeApplet::refreshVersionHint),
            connect(slice, &SliceModel::lockedChanged, this, &RadeApplet::refreshVersionHint),
            connect(slice, &SliceModel::readOnlyListenerChanged, this, &RadeApplet::refreshVersionHint),
            connect(slice, &SliceModel::radeSyncedChanged, this, &RadeApplet::refreshVersionHint)
        };
    }
    refreshReceiver();
}

void RadeApplet::refreshVersionHint()
{
    SliceModel* slice = m_boundReceiver.data();
    const QStringList fields = slice ? slice->radeVersionHint().split(QLatin1Char('|')) : QStringList{};
    // A changing SNR is still the same suggestion. A cleared hint ends it.
    const QString key = fields.size() == 3 ? fields[0] + QLatin1Char('|') + fields[1] : QString{};
    if (key != m_dismissedHint) {
        m_dismissedHint.clear();
    }
    bool dialOk = false;
    bool snrOk = false;
    const qint64 dial = fields.value(1).toLongLong(&dialOk);
    const int snr = fields.value(2).toInt(&snrOk);
    const DSPMode target = SliceModel::modeFromName(fields.value(0));
    const bool show = slice && slice == m_model->activeSlice() && dialOk && dial > 0 && snrOk
        && key != m_dismissedHint && qRound64(slice->frequency()) == dial
        && !m_model->isTransmitting() && !slice->isReadOnlyListener() && !slice->locked()
        && (!isRemoteModel() || m_model->isConnected()) && m_model->radeV2Enabled()
        && !m_synced && !slice->radeSynced() && isRadeDspMode(slice->dspMode())
        && isRadeDspMode(target) && fields[0] == SliceModel::modeName(target)
        && isRadeUpperDspMode(target) == isRadeUpperDspMode(slice->dspMode())
        && isRade2DspMode(target) != isRade2DspMode(slice->dspMode());
    m_visibleHint = show ? key : QString{};
    if (show) {
        const QString version = isRade2DspMode(target) ? tr("V2") : tr("V1");
        m_switchVersion->setText(tr("Try RADE %1 (%2)").arg(version, formatSnr(snr)));
    }
    m_switchVersion->setEnabled(show);
    m_switchVersion->setVisible(show);
    m_dismissVersion->setVisible(show);
}

void RadeApplet::acceptVersionHint()
{
    // A remote update or a change of active slice can race the click.
    const QString displayed = m_visibleHint;
    refreshVersionHint();
    if (displayed.isEmpty() || m_visibleHint != displayed) {
        return;
    }
    m_boundReceiver->setDspMode(SliceModel::modeFromName(displayed.section(QLatin1Char('|'), 0, 0)));
}

void RadeApplet::refreshLastCallsign()
{
    const SliceModel* slice = m_model->activeSlice();
    const bool v1 = slice && isRadeDspMode(slice->dspMode()) && !isRade2DspMode(slice->dspMode());
    m_lastDecodedLabel->setText(v1 && !slice->lastRadeRxCallsign().isEmpty()
                                    ? slice->lastRadeRxCallsign() : QStringLiteral("--"));
}

void RadeApplet::refreshReceiver()
{
    refreshLastCallsign();
    const SliceModel* active = m_model->activeSlice();
    m_synced = active && isRadeDspMode(active->dspMode()) && active->radeSynced();
    m_lastSnrDb = std::numeric_limits<double>::quiet_NaN();
    m_snrLabel->setText(formatSnr(m_lastSnrDb));
    m_freqOffsetLabel->setText(QStringLiteral("--"));
    if (active && m_synced) {
        onSnrChanged(active->sliceIndex(), static_cast<float>(active->snrDb()));
        onFreqOffsetChanged(active->sliceIndex(), static_cast<float>(active->radeFreqOffsetHz()));
    }
    repaintSyncIndicator();
    refreshVersionHint();

    // Reset button enabled iff the active slice has a RadeChannel. A remote
    // window has no RADE channel of its own (the Core runs the vocoder), so
    // it does not look one up; updateTransmitControlAvailability() gives
    // the button its reason there.
    if (!isRemoteModel()) {
        SliceModel* slice = m_model->activeSlice();
        bool hasChannel = false;
        if (slice) {
            const int sliceIdx = slice->sliceIndex();
            if (auto* eng = m_model->wdspEngine()) {
                hasChannel = (eng->radeChannel(sliceIdx) != nullptr);
            }
        }
        m_resetButton->setEnabled(hasChannel);
    }
    updateTransmitControlAvailability();
}

void RadeApplet::setTransmitPermitted(bool permitted, const QString& reason)
{
    m_transmitPermitted = permitted;
    m_transmitReason = reason.isEmpty()
        ? tr("Transmit controls are unavailable until the Core confirms "
             "transmit permission.")
        : reason;
    updateTransmitControlAvailability();
}

// R-R3-49 (parity Task 3): the profile combo and, in a remote window, Reset
// vocoder. Both key nothing; the Core takes them while its radio is off the
// air (transmitSettingsVersion 3).
void RadeApplet::setTxProfilePermitted(bool permitted, const QString& reason)
{
    m_txProfilePermitted = permitted;
    m_txProfileReason = reason.isEmpty()
        ? IStationLink::transmitSettingsUnavailableReason()
        : reason;
    updateTransmitControlAvailability();
}

void RadeApplet::updateTransmitControlAvailability()
{
    if (m_profileCombo) {
        static constexpr auto kSavedTooltip = "RadeSavedTransmitTooltip";
        static constexpr auto kSavedDescription = "RadeSavedTransmitDescription";
        static constexpr auto kSavedEnabled = "RadeSavedTransmitEnabled";
        if (!m_txProfilePermitted) {
            if (!m_profileCombo->property(kSavedTooltip).isValid()) {
                m_profileCombo->setProperty(kSavedTooltip, m_profileCombo->toolTip());
                m_profileCombo->setProperty(kSavedDescription,
                                            m_profileCombo->accessibleDescription());
                m_profileCombo->setProperty(kSavedEnabled, m_profileCombo->isEnabled());
            }
            m_profileCombo->setEnabled(false);
            m_profileCombo->setToolTip(m_txProfileReason);
            m_profileCombo->setAccessibleDescription(m_txProfileReason);
        } else if (m_profileCombo->property(kSavedTooltip).isValid()) {
            m_profileCombo->setEnabled(m_profileCombo->property(kSavedEnabled).toBool());
            m_profileCombo->setToolTip(m_profileCombo->property(kSavedTooltip).toString());
            m_profileCombo->setAccessibleDescription(
                m_profileCombo->property(kSavedDescription).toString());
            m_profileCombo->setProperty(kSavedTooltip, QVariant());
            m_profileCombo->setProperty(kSavedDescription, QVariant());
            m_profileCombo->setProperty(kSavedEnabled, QVariant());
        }
    }
    if (m_resetButton && isRemoteModel()) {
        // R-R3-49 (parity Task 3): the Core resets its own RADE transmit
        // vocoder (rade.resetVocoder) while it takes transmit settings and
        // its radio is off the air; otherwise the reason says why not.
        const QString reason = m_txProfilePermitted ? QString() : m_txProfileReason;
        m_resetButton->setEnabled(m_txProfilePermitted);
        m_resetButton->setToolTip(reason);
        m_resetButton->setAccessibleDescription(reason);
    }
}

void RadeApplet::onSyncChanged(int sliceId, bool synced)
{
    if (!m_model) {
        return;
    }
    SliceModel* slice = m_model->activeSlice();
    if (!slice || slice->sliceIndex() != sliceId) {
        return;
    }
    m_synced = synced;
    repaintSyncIndicator();
    refreshVersionHint();
}

void RadeApplet::onSnrChanged(int sliceId, float snrDb)
{
    if (!m_model) {
        return;
    }
    SliceModel* slice = m_model->activeSlice();
    if (!slice || slice->sliceIndex() != sliceId) {
        return;
    }
    m_lastSnrDb = static_cast<double>(snrDb);
    if (m_snrLabel) {
        m_snrLabel->setText(formatSnr(m_lastSnrDb));
        m_snrLabel->setStyleSheet(QStringLiteral(
            "QLabel { color: %1; font-size: 11px; "
            "font-weight: bold; background: transparent; }")
                .arg(snrColour(m_lastSnrDb)));
    }
    repaintSyncIndicator();
}

void RadeApplet::onFreqOffsetChanged(int sliceId, float hz)
{
    if (!m_model) {
        return;
    }
    SliceModel* slice = m_model->activeSlice();
    if (!slice || slice->sliceIndex() != sliceId) {
        return;
    }
    if (m_freqOffsetLabel) {
        m_freqOffsetLabel->setText(QString::asprintf("%+.0f Hz",
                                                     static_cast<double>(hz)));
    }
}

void RadeApplet::onResetVocoderClicked()
{
    if (!m_model) {
        return;
    }
    if (isRemoteModel()) {
        // R-R3-49 (parity Task 3): the Core's RADE channel, through the
        // Core; a refusal comes back as a notice.
        if (!m_txProfilePermitted) {
            return;
        }
        IStationLink* const link = m_model->stationLink();
        const IStationLink::CommandOutcome outcome = link != nullptr
            ? link->requestRadeResetVocoder()
            : IStationLink::CommandOutcome{false,
                  IStationLink::transmitSettingsUnavailableReason()};
        if (!outcome.sent) {
            m_model->reportStationSliceCommandRejected(outcome.reason);
        }
        return;
    }
    SliceModel* slice = m_model->activeSlice();
    if (!slice) {
        return;
    }
    auto* eng = m_model->wdspEngine();
    if (!eng) {
        return;
    }
    if (RadeChannel* ch = eng->radeChannel(slice->sliceIndex())) {
        ch->resetTx();
    }
}

void RadeApplet::onActiveProfileChanged(const QString& name)
{
    if (!m_profileCombo) {
        return;
    }
    QSignalBlocker block(m_profileCombo);
    m_profileCombo->setCurrentIndex(m_profileCombo->findText(name));
}

void RadeApplet::onProfileComboActivated(const QString& name)
{
    // R-R3-21: the microphone profile is a transmit setting; R-R3-49
    // (parity Task 3): the Core takes it off the air.
    if (!m_model || !m_txProfilePermitted) {
        return;
    }
    auto* mgr = m_model->micProfileManager();
    if (!mgr) {
        return;
    }
    if (!mgr->setActiveProfile(name, &m_model->transmitModel())) {
        onActiveProfileChanged(mgr->activeProfileName());
    }
}

void RadeApplet::repaintSyncIndicator()
{
    if (!m_syncIndicator) {
        return;
    }
    // Decision matrix:
    //   not synced              -> dim grey (#7a8088)
    //   synced + snr < 5 dB    -> yellow   (#e6c200)
    //   synced + snr >= 5 dB   -> green    (#4caf50)
    //   synced + snr NaN        -> yellow (treated as marginal)
    QString colour;
    if (!m_synced) {
        colour = QStringLiteral("#7a8088");
    } else if (qIsNaN(m_lastSnrDb) || m_lastSnrDb < kGoodSnrDb) {
        colour = QStringLiteral("#e6c200");
    } else {
        colour = QStringLiteral("#4caf50");
    }
    m_syncIndicator->setStyleSheet(QStringLiteral(
        "QLabel { background: %1; border-radius: 6px; }").arg(colour));
}

}  // namespace NereusSDR
