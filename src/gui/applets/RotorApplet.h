// no-port-check: NereusSDR-original. The Rotor applet around the dial
// ported from Longpath (RotorDialWidget carries that port's header).

// SPDX-License-Identifier: GPL-3.0-or-later
//
// =================================================================
// src/gui/applets/RotorApplet.h  (NereusSDR)
// =================================================================
//
// NereusSDR-original; no upstream port. Rotor control plan, Task 6.
//
// Turns the station's antenna rotor, as the rotor mockup draws it
// (docs/architecture/2026-10-07-rotor-control-mockup.html): a status line,
// the dial (gui/widgets/RotorDialWidget), the heading readout with "to go"
// under it, CCW / STOP / CW held to turn, Down / Up on an az/el rotor,
// short and long path, the presets and a "Turn to" callsign box.
//
// It reads the rotor object (RadioModel::rotorModel()) and turns the rotor
// through RotorCommandSink, so it never asks whether this process or a
// remote Core runs the rotor. With no rotor, a rotor not connected or a
// Core too old the controls stay, greyed, with the reason.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-10-08  J.J. Boyd / KG4VCF  Created (rotor control plan, Task 6).
//                                    AI-assisted via Anthropic Claude Code.
//   2026-11-30  J.J. Boyd / KG4VCF  Turn to a callsign aims at the QRZ
//                                    location when QRZ answers within 3 s
//                                    (setQrzLookup), else at the middle of
//                                    the country as before. AI-assisted via
//                                    Anthropic Claude Code (Opus 5.5).
// =================================================================

#pragma once

#include "AppletWidget.h"
#include "core/QrzBeam.h"
#include "models/RotorCommandSink.h"

#include <QElapsedTimer>
#include <QPointer>
#include <QTimer>

class QGridLayout;
class QLabel;
class QLineEdit;
class QPushButton;
class QWidget;

namespace NereusSDR {

class RotorDialWidget;
namespace RotorLink { class RotorModel; }

class RotorApplet : public AppletWidget {
    Q_OBJECT
public:
    /// The contract's hold dead man: a held turn button repeats this often
    /// (the Core stops 750 ms after the last repeat).
    static constexpr int kHoldRepeatMs = 250;
    /// The Core calls a heading stale after this long without a reply
    /// (the contract's positionFresh).
    static constexpr int kStaleAfterMs = 1500;

    /// The rotor and the commands of `model` (RadioModel::rotorModel(),
    /// RadioModel as the RotorCommandSink).
    explicit RotorApplet(RadioModel* model, QWidget* parent = nullptr);
    /// For tests: a rotor object and a command sink of their own; `model`
    /// may be null.
    RotorApplet(RadioModel* model, RotorLink::RotorModel* rotor,
                RotorCommandSink* commands, QWidget* parent = nullptr);
    ~RotorApplet() override;

    QString appletId()    const override { return QStringLiteral("rotor"); }
    QString appletTitle() const override { return QStringLiteral("Rotor"); }
    void syncFromModel() override;

protected:
    // A hold ends when the applet hides or its window loses activation:
    // the release may never arrive there (final review M3).
    void hideEvent(QHideEvent* event) override;
    void changeEvent(QEvent* event) override;

public:

    RotorDialWidget* dial() const { return m_dial; }
    /// Why the controls are greyed, or empty while they work.
    QString disabledReason() const { return m_disabledReason; }
    bool longPath() const { return m_longPath; }

    /// The window's QRZ lookup. With it set and QRZ able to answer, Turn
    /// to a callsign aims at the QRZ location when it arrives within the
    /// wait; otherwise, as without it, at the middle of the country.
    void setQrzLookup(QrzBeam::Lookup lookup) { m_qrzLookup = std::move(lookup); }
    /// Tests: a shorter wait than QrzBeam::kWaitMs.
    void setQrzWaitMsForTest(int ms) { m_qrzWaitMs = ms; }

    static QString aimedAtQrzText() { return QStringLiteral("Aimed at the QRZ location."); }
    static QString aimedAtCountryText()
    {
        return QStringLiteral("Aimed at the middle of the country.");
    }

private:
    void buildUi();
    void bindRotor();
    void updateStatus();
    void updateReadout();
    void updateControls();
    void rebuildPresets();
    void updateMessage();

    void startHold(QPushButton* button, RotorCommandSink::Nudge direction);
    void endHold();
    void repeatHold();

    void sendTarget(double azimuthDeg, double elevationDeg, bool fromDial);
    void sendStop();
    void sendTurnToCall();
    void finishTurnToCall(const QString& call, bool longPath,
                          const std::optional<GeoPosition>& at);
    // The Core's verdict on a command sent to a remote Core.
    void onCommandFinished(quint32 commandId, bool accepted, const QString& reason);
    void noteSent(bool sent, const QString& reason, bool fromDial);

    QPushButton* makeButton(const QString& text, const QString& objectName);

    QPointer<RotorLink::RotorModel> m_rotor;
    RotorCommandSink* m_commands{nullptr};

    RotorDialWidget* m_dial{nullptr};
    QLabel* m_statusDot{nullptr};
    QLabel* m_statusText{nullptr};
    QLabel* m_heading{nullptr};
    QLabel* m_target{nullptr};
    QPushButton* m_ccw{nullptr};
    QPushButton* m_stop{nullptr};
    QPushButton* m_cw{nullptr};
    QWidget* m_elevationRow{nullptr};
    QPushButton* m_down{nullptr};
    QPushButton* m_up{nullptr};
    QPushButton* m_shortPath{nullptr};
    QPushButton* m_longPathButton{nullptr};
    QLabel* m_presetsLabel{nullptr};
    QWidget* m_presetsBox{nullptr};
    QGridLayout* m_presetsGrid{nullptr};
    QLabel* m_noPresets{nullptr};
    QLabel* m_turnToLabel{nullptr};
    QLineEdit* m_call{nullptr};
    QPushButton* m_turnTo{nullptr};
    QLabel* m_reason{nullptr};

    QString m_disabledReason;
    QString m_message;            // the last refusal, until the next command
    QString m_presetsShown;
    bool m_longPath{false};
    bool m_controlsEnabled{false};

    // The hold dead man.
    QTimer m_holdTimer;
    bool m_holding{false};
    // The button the hold belongs to; each repeat checks it is still down.
    QPointer<QPushButton> m_holdButton;
    RotorCommandSink::Nudge m_holdDirection{RotorCommandSink::Nudge::Cw};

    // A command waiting on a remote Core's verdict.
    quint32 m_pendingCommandId{0};
    bool m_pendingFromDial{false};

    // Turn to a callsign waiting on QRZ. Any newer command (another Turn,
    // a preset, the dial, Stop, a hold) moves it on, so the waiting turn
    // is dropped.
    QrzBeam::Lookup m_qrzLookup;
    int m_qrzWaitMs{QrzBeam::kWaitMs};
    quint64 m_turnToGeneration{0};

    // How long ago the rotor last answered (for "Last heard Ns ago").
    QElapsedTimer m_lastFresh;
    bool m_seenStale{false};
    qint64 m_staleOffsetMs{0};
    QTimer m_staleTicker;
};

} // namespace NereusSDR
