// --- From SerialPortPTT.cs ---
//=================================================================
// SerialPortPTT.cs
//=================================================================
// Copyright (C) 2005  Bill Tracey
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
//=================================================================
// This class is used to implement a PTT using RTS or DTS 
//=================================================================

// --- From CATCommands.cs ---
//=================================================================
// CATCommands.cs
//=================================================================
// Copyright (C) 2005  Bob Tracy
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
//
// You may contact the author via email at: k5kdn@arrl.net
//=================================================================
// Continual modifications Copyright (C) 2019-2026 Richard Samphire (MW0LGE)
/*
Modifications to support the Behringer Midi controllers
by Chris Codella, W2PA, April 2017.  Indicated by //-W2PA comment lines.
Added extended CAT commands for APF funtions - May 2017.
*/
//=================================================================

// Ported from Thetis Project Files/Source/Console/CAT/SerialPortPTT.cs and CATCommands.cs
// Modification history (NereusSDR):
// 2026-12-25 - The Input PTT port's RTS and DTR lines are on while it is used,
//              a release counts only once they settle, and with no slice
//              chosen the switch keys the transmit slice. Joe Torrey (WD5Y)
//              reported the switch box that did not key. J.J. Boyd (KG4VCF),
//              AI-assisted via Anthropic Claude Code.
// 2026-10-04 - Track scoped PTT restart continuation for nested preferences.
//              J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-10-04 - Composite release-armed input PTT and requesting serial close by
//              J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-10-04 - Independently implemented native PTY lifecycle and transport diagnostics,
//              same author and AI tooling; no new upstream port.
// 2026-10-04 - Native separate Hamlib dialect and guarded lifecycle integration,
//              J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex; no new Thetis port.
// 2026-10-06 - Export the class from the Windows Core DLL so the GUI and tests
//              can use its signals. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-10-06 - AI and ZZAI change automatic information for this run only;
//              the saved Setup checkbox sets it at start, as Thetis does.
//              J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// 2026-10-12 - A refused setting hands back the rule it broke, for the page
//              or the connected app to show. J.J. Boyd (KG4VCF), AI-assisted
//              via Anthropic Claude Code.
// 2026-10-26 - sessionHandle keeps a session alive across a held CAT TX's
//              replay; an idle PTT pin no longer cancels a held CAT TX.
//              J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
#pragma once
#include "core/NereusCoreExport.h"
#include "CatModelAdapter.h"
#include "CatTxCoordinator.h"
#include "CatSettings.h"
#include "CatRxCommands.h"
#include "CatDspCommands.h"
#include "CatTxCommands.h"
#include "CatGlobalCommands.h"
#include "CatSession.h"
#include "CatParser.h"
#include "CatCommandRouter.h"
#include "CatTcpTransport.h"
#include "CatSerialTransport.h"
#include "CatPtyTransport.h"
#include "CatReporter.h"
#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QHash>
#include <array>
#include <memory>
namespace NereusSDR {
class RadioModel;
class NEREUS_CORE_EXPORT CatService : public QObject {
    Q_OBJECT
public:
    explicit CatService(RadioModel& model, QObject* parent = nullptr);
    ~CatService() override;
    bool applyChannelConfig(int, const CatEndpointConfig&);
    // `reason`: when a change is refused for a cause the operator can act
    // on, the sentence that says it; empty on success and on any other refusal.
    bool reconfigureChannel(int, const CatEndpointConfig&, QString* reason = nullptr);
    bool reconfigureGlobal(const CatGlobalConfig&, QString* reason = nullptr);
    QByteArray testCommand(int, const QByteArray&);
    CatEndpointConfig channelConfig(int) const;
    void startConfigured();
    void stopAll();
    void beginRetirement();
    bool isStarted() const { return m_started; }
    bool isListening(int channel) const;
    QString channelState(int channel) const;
    QString ptySlavePath(int channel) const;
    CatPtyTransport* ptyTransport(int channel) const;
    QString transportState(int channel, CatTransportKind kind) const;
    CatGlobalConfig globalConfig() const;
    bool applyGlobalConfig(const CatGlobalConfig&);
    bool autoInformationActive() const;
    void setAutoInformation(bool on);
    quint64 openSession(int channel, CatTransportKind);
    void closeSession(quint64);
    CatSession* session(quint64);
    // The same session, shared: a caller that runs a command on it keeps
    // it alive for the call, as processFrame does.
    std::shared_ptr<CatSession> sessionHandle(quint64);
    QByteArray processFrame(quint64, const QByteArray&);
    void processBytes(quint64, const QByteArray&);
    void sendToSession(quint64, const QByteArray&);
    void sendToGuid(const QUuid&, const QByteArray&);
    QList<quint64> sessionIds(int channel) const;
    int clientCount(int channel) const;
    int rigctldClientCount(int channel) const;
    QHostAddress rigctldBoundAddress(int channel) const;
    quint16 rigctldBoundPort(int channel) const;
    QHostAddress boundAddress(int channel) const;
    quint16 boundPort(int channel) const;
    void applyPttSample(int channel, bool cts, bool dsr);
    QString pttState() const { return m_pttState; }
    CatSerialTransport* serialTransport(int channel) const;
    void setPttLineSettleMsForTest(int ms) { m_pttLineSettleMs = ms; }
    bool setSerialTransportFactoryForTest(std::function<std::shared_ptr<CatSerialTransport>()> factory);
    CatReporter& reporter() { return *m_reporter; }
    CatTxCoordinator& txCoordinator() { return m_txCoordinator; }
    CatModelAdapter& adapter() { return m_adapter; }
    CatSettings& settings() { return m_settings; }
    CatCommandRouter& router() { return m_router; }
signals:
    void channelStateChanged(int channel, QString state);
    void configurationChanged(int channel);
    void ptyPathChanged(int channel, QString path);
    void transportStateChanged(int channel, CatTransportKind kind, QString state);
    void globalConfigurationChanged();
    void autoInformationChanged(bool on);
    void sessionClosed(quint64 sessionId);
    void radioDisconnected();
    void clientCountChanged(int channel, int count);
    void rigctldClientCountChanged(int channel, int count);
    void pttStateChanged(QString state);
    void messageLogged(int channel, bool inbound, QByteArray bytes);
private:
    struct Channel {
        CatEndpointConfig config;
        bool configured{false};
        quint64 revision{0};
        QString state{"Stopped"};
        std::shared_ptr<CatTcpTransport> tcp;
        std::shared_ptr<CatTcpTransport> rigctld;
        std::shared_ptr<CatSerialTransport> serial;
        std::shared_ptr<CatPtyTransport> pty;
        quint64 ptySession{0};
        QHash<CatTransportKind, QString> transportStates;
    };
    struct PttInput {
        quint64 sessionId{0};
        int channel{1};
        CatBinding binding;
        bool useCts{false}; bool useDsr{false};
        bool armed{false}; bool asserted{false};
        std::shared_ptr<CatSerialTransport> transport;
        bool separate{false};
        QElapsedTimer linesOn;   // since RTS and DTR came on
    };
    void startPtt();
    void stopPtt();
    void setPttState(const QString& state);
    void closeSerialChannel(int channel, const std::shared_ptr<CatSerialTransport>& transport);
    void startChannel(int channel);
    void captureRestoredSlice(int sliceId);
    void startPty(int channel);
    void startRigctld(int channel);
    void setTransportState(int channel, CatTransportKind kind, const QString& state);
    void updateChannelState(int channel);
    void stopChannel(int channel);
    quint64 createTransportSession(int channel, CatTransportKind, std::function<bool(quint64, const QByteArray&)>, std::function<void(quint64)>);
    bool validChannel(int channel) const;
    void setState(int channel, const QString&);
    QPointer<RadioModel> m_model;
    CatModelAdapter m_adapter;
    CatTxCoordinator m_txCoordinator;
    CatSettings m_settings;
    CatRxCommands m_rxCommands;
    CatDspCommands m_dspCommands;
    CatTxCommands m_txCommands;
    CatGlobalCommands m_globalCommands;
    CatCommandCatalog m_catalog;
    CatParser m_parser;
    CatCommandRouter m_router;
    std::array<Channel, 4> m_channels;
    QHash<quint64, std::shared_ptr<CatSession>> m_sessions;
    QHash<quint64, std::shared_ptr<CatSession>> m_testers;
    std::unique_ptr<CatReporter> m_reporter;
    std::shared_ptr<PttInput> m_ptt;
    QString m_pttState{"Stopped"};
    // A port may be slow to report a line wired back to it. A release seen
    // sooner than this after RTS and DTR come on does not count.
    int m_pttLineSettleMs{250};
    std::function<std::shared_ptr<CatSerialTransport>()> m_serialFactory;
    quint64 m_nextSessionId{0};
    quint64 m_lifecycleGeneration{0};
    quint64 m_globalRevision{0};
    std::optional<CatGlobalConfig> m_desiredGlobal;
    // Run-only AI/ZZAI state; cleared when the operator changes the Setup checkboxes.
    std::optional<bool> m_aiOverride;
    quint64 m_aiOverrideRevision{0};
    // Only nested callbacks of an explicit ingress change inherit its restart.
    struct PttRestart { quint64 generation; quint64 revision; };
    std::optional<PttRestart> m_pendingPttRestart;
    quint64 m_consumedPttRestartRevision{0};
    bool m_destroying{false};
    bool m_started{false};
};
} // namespace NereusSDR
