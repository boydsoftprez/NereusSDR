#pragma once
// no-port-check: NereusSDR-original. Other programs on this computer turn
// the rotor by sending PstRotator commands to the window.

// SPDX-License-Identifier: GPL-3.0-or-later
//
// =================================================================
// src/models/PstRotatorListener.h  (NereusSDR)
// =================================================================
//
// NereusSDR-original; no upstream port. Rotor other-programs plan, Task 1.
//
// GridTracker, N1MM Logger+, Log4OM and other programs aim a beam by
// sending PstRotator's UDP commands, one datagram each:
//
//   <PST><AZIMUTH>273</AZIMUTH></PST>
//   <PST><ELEVATION>30</ELEVATION></PST>
//   <PST><STOP>1</STOP></PST>
//
// These are the command strings Thetis's rotator meter item sends to
// PstRotator (From Thetis MeterManager.cs:16429-16431 [v2.10.3.15]; the same
// strings as RotatorItem's kPstRotatorAzCommand, kPstRotatorEleCommand and
// kPstRotatorStopCommand, which this file does not include: it is not GUI).
// No GridTracker code is used.
//
// With "Let other programs on this computer turn the rotor" on (a window
// preference, Rotor/OtherProgramsEnabled, off by default), the window
// listens on 127.0.0.1 only, on Rotor/OtherProgramsPort (12000 by
// default, PstRotator's), and turns the rotor through the window's
// RotorCommandSink, whether the rotor is this computer's or a remote
// Core's. A port another program already holds is shown, never shared
// (no ShareAddress, no ReuseAddressHint). Turning while on the air is
// allowed (JJ's rule): there is no transmit check.
//
// Main thread only, like the window's other helpers.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-05  J.J. Boyd / KG4VCF  Created (rotor other-programs plan,
//                                    Task 1). AI-assisted via Anthropic
//                                    Claude Code (Opus 5.5).
//   2026-12-05  J.J. Boyd / KG4VCF  Final review fixes: on Windows a port
//                                    another program holds on 0.0.0.0 or
//                                    127.0.0.1 is found in the system's UDP
//                                    table before binding (I1); a bind that
//                                    fails for another reason says so (M3);
//                                    only datagrams from this computer are
//                                    read (M4); an elevation-only aim reads
//                                    as one (M6). AI-assisted via Anthropic
//                                    Claude Code (Opus 5.5).
//   2026-12-06  J.J. Boyd / KG4VCF  PR 846 review fixes: a remote Core's
//                                    later refusal of an aim or stop shows
//                                    on the status line (commandFinished,
//                                    fed by RadioModel::stationCommandFinished);
//                                    a port in use is tried again every
//                                    5 seconds until it frees. AI-assisted
//                                    via Anthropic Claude Code (Opus 5.5).
// =================================================================

#include "core/NereusCoreExport.h"

#include <QByteArray>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QtGlobal>

class QTimer;
class QUdpSocket;

namespace NereusSDR {

class RotorCommandSink;
namespace RotorLink { class RotorModel; }

class NEREUS_CORE_EXPORT PstRotatorListener : public QObject {
    Q_OBJECT

public:
    /// PortInUse also covers a bind that failed for another reason; the
    /// status line then says why (statusText()).
    enum class State { Off, Listening, PortInUse };
    static constexpr quint16 kDefaultPort = 12000;
    static constexpr const char* kEnabledKey = "Rotor/OtherProgramsEnabled";
    static constexpr const char* kPortKey    = "Rotor/OtherProgramsPort";
    /// The port range the setup page offers (no system ports).
    static constexpr int kMinPort = 1024;
    static constexpr int kMaxPort = 65535;
    /// While the port is in use (or listening failed), binding is tried
    /// again this often, so listening starts by itself once the port frees.
    static constexpr int kRetryIntervalMs = 5000;

    PstRotatorListener(RotorCommandSink* sink, RotorLink::RotorModel* rotor,
                       QObject* parent = nullptr);
    ~PstRotatorListener() override;

    /// Read the keys; start listening if enabled.
    void loadSettings();
    /// Save the key, then bind or unbind.
    void setEnabled(bool on);
    /// Save the key (clamped to kMinPort..kMaxPort), rebind if enabled.
    void setPort(quint16 port);
    bool enabled() const { return m_enabled; }
    quint16 port() const { return m_port; }
    State state() const { return m_state; }
    /// The status line, plain English.
    QString statusText() const;
    /// True while the status line says the last command was not carried
    /// out (the setup page shows it in the warning style).
    bool lastCommandRefused() const;

    /// Parsing, testable without a socket. Returns false for anything that
    /// is not one of the three commands.
    /// azimuthDeg is already reduced into 0 to under 360 by parse() (-90
    /// is 270, 370 is 10), or -1 when the datagram had none. elevationDeg
    /// is 0 or more, or -1 when the datagram had none.
    struct Command {
        bool stop{false};
        double azimuthDeg{-1};
        double elevationDeg{-1};
    };
    static bool parse(const QByteArray& datagram, Command* out);
    /// Parse and act (tests call it).
    void handleDatagram(const QByteArray& datagram);

    /// A remote Core answered command `commandId` (RadioModel's
    /// stationCommandFinished, connected by the constructor when the sink is
    /// a RadioModel). When it is the last aim or stop sent for another
    /// program and the Core refused it, the status line says so, with the
    /// Core's reason. Any other id is ignored.
    void commandFinished(quint32 commandId, bool accepted, const QString& reason);

    /// Tests shorten the retry interval (kRetryIntervalMs otherwise).
    void setRetryIntervalForTesting(int ms);

signals:
    /// State or status text changed.
    void stateChanged();

private:
    enum class Event { None, Aimed, Stopped, AimRefused, StopRefused };

    RotorCommandSink* sink() const;
    // `quiet`: a timed retry, which logs nothing when the port is still
    // in use (the first failure already did).
    void bindSocket(bool quiet = false);
    void closeSocket();
    void retryBind();
    void readPending();
    void record(Event event, double azimuthDeg, double elevationOnlyDeg,
                const QString& reason);

    RotorCommandSink* m_sink{nullptr};
    // When the sink is a QObject (RadioModel), whether it is still there.
    QPointer<QObject> m_sinkObject;
    bool m_sinkIsObject{false};
    QPointer<RotorLink::RotorModel> m_rotor;
    QUdpSocket* m_socket{nullptr};  // Qt child while listening
    QTimer* m_retryTimer{nullptr};  // Qt child; runs only while PortInUse

    bool m_enabled{false};
    quint16 m_port{kDefaultPort};
    State m_state{State::Off};
    // Empty when the port is in use; otherwise why listening failed.
    QString m_bindFailure;

    Event m_lastEvent{Event::None};
    double m_lastAzimuthDeg{-1.0};
    // 0 or more when the last aim was elevation alone (the status line
    // names the elevation, not the azimuth it kept); -1 otherwise.
    double m_lastElevationOnlyDeg{-1.0};
    QString m_lastReason;
    QString m_lastTime;
    // The id the last aim or stop left for a remote Core under (0 when it
    // went to this computer's rotor, which answers at once), so the Core's
    // later answer can be matched to it.
    quint32 m_pendingCommandId{0};
};

} // namespace NereusSDR
