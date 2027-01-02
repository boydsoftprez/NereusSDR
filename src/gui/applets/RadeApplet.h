// SPDX-License-Identifier: GPL-2.0-or-later
//
// NereusSDR - RadeApplet: RADE-mode control + status applet.
//
// NEW NereusSDR-native applet, no upstream Thetis equivalent.  RADE is
// the FreeDV RADE neural voice codec port (Phase 3R); the channel
// itself lives in src/core/RadeChannel.{h,cpp} (Tasks I1-I3).  This
// applet surfaces the RadeChannel control + status to the user when
// the active slice is in RADE or RADE2, or in NORA V2, PACE V1 or MONDRIAN.
//
// Modification history (NereusSDR):
//   2026-12-31 - The panel is titled Digital Voice and serves NORA V2, PACE V1
//                and MONDRIAN too (R-DV-11). Its id stays RADE, so a saved layout
//                keeps its place. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                Claude Code.
//   2026-12-17 - RADE desktop and Reporter updates. J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-05-11 - Created for Phase 3R Task L2 by J.J. Boyd (KG4VCF),
//                with AI-assisted implementation via Anthropic Claude
//                Code.  Structural pattern follows PhoneCwApplet
//                (NereusSDR PhoneCwApplet, GPLv2).
//   2026-09-25 - R-R3-49 (parity Task 3): setTxProfilePermitted; a remote
//                window's Reset vocoder resets the Core's. J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-17 - Follow the active profile and per-slice decoder status.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.

#pragma once

#include "AppletWidget.h"

#include <QPointer>
#include <QTimer>
#include <limits>

class QComboBox;
class QLabel;
class QPushButton;

namespace NereusSDR {

class SliceModel;

// RadeApplet - applet surface for the RADE neural voice codec.
//
// Controls:
//   * TX mic profile combo, showing the profile in use on the Core.
//   * Sync indicator: dim-grey / yellow / green LED based on the active
//     slice's RADE sync state and SNR estimate.
//   * SNR readout: mirrors the VfoWidget L1 SNR row format
//     ("+N dB" / " -   - " / colour by threshold).
//   * Freq offset readout (Hz, drives off the new
//     RadioModel::radeFreqOffsetChanged signal).
//   * Last decoded callsign on the active slice, including a remote Core
//     (RADE V1 and the N4IP modes, which add the grid square).
//   * "Reset vocoder" button - calls DigitalVoiceChannel::resetTx on the
//     active slice's channel.  Disabled if the slice has none.
//
// Availability is gated on the active slice's DSPMode being a digital
// voice mode: in any other the parent panel grays it with the reason.
// MainWindow tracks the mode-change in the same lambda that flips
// PhoneCwApplet between Phone/CW/FM pages.
class RadeApplet : public AppletWidget {
    Q_OBJECT

public:
    explicit RadeApplet(RadioModel* model, QWidget* parent = nullptr);
    ~RadeApplet() override = default;

    QString appletId()    const override { return QStringLiteral("RADE"); }
    QString appletTitle() const override { return QStringLiteral("Digital Voice"); }
    void syncFromModel() override;
    // R-R3-21: the profile combo writes the TX microphone profile, so it
    // follows the negotiated transmit permission (a remote model starts
    // denied; MainWindow::applyRemoteRoleGating pushes the Core's answer).
    // Reset vocoder acts on this computer's own RADE channel, which a
    // remote window never has, so remotely it stays unavailable: with the
    // transmit reason while transmit is denied, and with a reason naming
    // the station computer once it is permitted. Local direct mode is
    // unchanged.
    void setTransmitPermitted(bool permitted, const QString& reason = QString());
    // R-R3-49 (parity Task 3): the profile combo and, in a remote window,
    // Reset vocoder. There the combo lists the Core's profiles and selects
    // through the Core, and Reset vocoder asks the Core to reset its RADE
    // transmit vocoder (transmitSettingsVersion 3); both are live while its
    // radio is off the air. Neither keys the radio.
    void setTxProfilePermitted(bool permitted, const QString& reason = QString());

    // Test seams (Phase 3R L2).  Exposed so tst_rade_applet can verify
    // text / colour / wiring without depending on widget geometry.
    QComboBox*   profileComboForTest()       const { return m_profileCombo; }
    QLabel*      snrLabelForTest()           const { return m_snrLabel; }
    QLabel*      freqOffsetLabelForTest()    const { return m_freqOffsetLabel; }
    QLabel*      lastDecodedLabelForTest()   const { return m_lastDecodedLabel; }
    QLabel*      syncIndicatorForTest()      const { return m_syncIndicator; }
    QPushButton* resetVocoderButtonForTest() const { return m_resetButton; }

    // The Heard row works in USB and LSB too, where the other rows are grayed.
    bool eventFilter(QObject* watched, QEvent* event) override;

protected:
    void setContentAvailable(bool available) override;

signals:
    void analogMonitorRequested();

private slots:
    // Subscribed to RadioModel::radeSyncChanged.  Filters to the
    // active-slice ID then updates m_syncIndicator colour.
    void onSyncChanged(int sliceId, bool synced);

    // Subscribed to RadioModel::radeSnrChanged.  Filters to the
    // active-slice ID then updates m_snrLabel text + colour.
    void onSnrChanged(int sliceId, float snrDb);

    // Subscribed to RadioModel::radeFreqOffsetChanged (added in L2
    // alongside this applet).  Filters to the active-slice ID then
    // updates m_freqOffsetLabel.
    void onFreqOffsetChanged(int sliceId, float hz);

    // Reset vocoder button click.  Looks up the active slice's voice
    // channel and calls resetTx() if present.
    void onResetVocoderClicked();

    // Active-slice or active-profile changed -> resync the profile
    // combo display (without re-invoking setActiveProfile).
    void onActiveProfileChanged(const QString& name);

    // User changed the profile combo selection -> push to
    // MicProfileManager::setActiveProfile.
    void onProfileComboActivated(const QString& name);

private:
    void buildUI();
    void wireSignals();
    void bindReceiver();
    void refreshReceiver();
    void refreshLastCallsign();
    void refreshVersionHint();
    void buildRadeControls(QWidget* parent);
    void refreshRadeControls();
    void refreshNeuralControls(const SliceModel* slice);
    void applyReceiveChoice();
    void selectTransmitMode(const QString& key);
    QWidget* m_radeControls{nullptr};
    QLabel* m_receiveStatus{nullptr};
    QComboBox* m_receiveVersion{nullptr};
    QComboBox* m_receiveSideband{nullptr};
    QComboBox* m_transmitMode{nullptr};
    QPushButton* m_matchTransmit{nullptr};
    QPushButton* m_analogButton{nullptr};
    QString m_matchTarget;
    void acceptVersionHint();
    // The digital voice mode heard (R-DV-19).
    void refreshHeard();
    QWidget* m_rowsAbove{nullptr};
    QWidget* m_rowsBelow{nullptr};
    QWidget* m_heardRow{nullptr};
    QLabel* m_heardValue{nullptr};
    QPushButton* m_heardSwitch{nullptr};
    QTimer m_heardClock; // counts "12 s ago"
    QString m_heardShown;
    QList<QMetaObject::Connection> m_receiverConnections;
    QPointer<SliceModel> m_boundReceiver;
    QString m_visibleHint;
    QString m_dismissedHint;
    QPushButton* m_switchVersion{nullptr};
    QPushButton* m_dismissVersion{nullptr};

    // Update m_syncIndicator stylesheet for the current sync + SNR pair.
    void repaintSyncIndicator();

    // Applies m_transmitPermitted / m_transmitReason to the profile combo
    // and, on a remote model, to Reset vocoder.
    void updateTransmitControlAvailability();
    bool isRemoteModel() const;

    // Active sync + SNR state cached for the indicator colour logic
    // (sync false -> grey, sync true & snr < 5 -> yellow,
    // sync true & snr >= 5 -> green).
    bool   m_synced{false};
    double m_lastSnrDb{std::numeric_limits<double>::quiet_NaN()};

    QComboBox*   m_profileCombo{nullptr};
    QLabel*      m_syncIndicator{nullptr};
    QLabel*      m_snrLabel{nullptr};
    QLabel*      m_freqOffsetLabel{nullptr};
    QLabel*      m_lastDecodedLabel{nullptr};
    QPushButton* m_resetButton{nullptr};

    bool    m_transmitPermitted{true};
    QString m_transmitReason;
    bool    m_txProfilePermitted{true};
    QString m_txProfileReason;
};

}  // namespace NereusSDR
