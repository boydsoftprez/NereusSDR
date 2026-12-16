#pragma once
#include "core/NereusCoreExport.h"

// =================================================================
// src/core/mmio/MmioEndpoint.h  (NereusSDR)
// =================================================================
//
// Ported from Thetis source:
//   Project Files/Source/Console/MeterManager.cs, original licence from Thetis source is included below
//
// =================================================================
// Modification history (NereusSDR):
//   2026-04-17 — Reimplemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted transformation via Anthropic
//                 Claude Code.
//   2026-10-25 — Thetis 4-character endpoint ID, direction, outbound
//                 terminator, UDP send target and outbound queue
//                 (clsMMIO). J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
// =================================================================

/*  MeterManager.cs

This file is part of a program that implements a Software-Defined Radio.

This code/file can be found on GitHub : https://github.com/ramdor/Thetis

Copyright (C) 2020-2026 Richard Samphire MW0LGE

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.

The author can be reached by email at

mw0lge@grange-lane.co.uk
*/
//
//============================================================================================//
// Dual-Licensing Statement (Applies Only to Author's Contributions, Richard Samphire MW0LGE) //
// ------------------------------------------------------------------------------------------ //
// For any code originally written by Richard Samphire MW0LGE, or for any modifications       //
// made by him, the copyright holder for those portions (Richard Samphire) reserves the       //
// right to use, license, and distribute such code under different terms, including           //
// closed-source and proprietary licences, in addition to the GNU General Public License      //
// granted above. Nothing in this statement restricts any rights granted to recipients under  //
// the GNU GPL. Code contributed by others (not Richard Samphire) remains licensed under      //
// its original terms and is not affected by this dual-licensing statement in any way.        //
// Richard Samphire can be reached by email at :  mw0lge@grange-lane.co.uk                    //
//============================================================================================//

#include <QObject>
#include <atomic>
#include <QString>
#include <QUuid>
#include <QHash>
#include <QVariant>
#include <QReadWriteLock>
#include <QDateTime>
#include <QByteArray>
#include <QMutex>
#include <QQueue>
#include <QStringList>

namespace NereusSDR {

class ITransportWorker;

// From Thetis MeterManager.cs:41612 [v2.10.3.15] — the outbound
// queue keeps at most 1000 messages.
constexpr int kMaxOutbound = 1000;
// From Thetis MeterManager.cs:42013 [v2.10.3.15] — each send drains at
// most 20 queued messages.
constexpr int kSendBatch = 20;

// Phase 3G-6 block 5 — one MMIO endpoint (connection + format +
// variable cache). Endpoints are the primary entity in the MMIO
// subsystem; variables are discovered by parsing incoming payloads,
// not pre-configured.
//
// Matches Thetis's `clsMMIO` from MeterManager.cs but NereusSDR uses
// a QHash + QReadWriteLock instead of Thetis's ConcurrentDictionary.
// Reads are read-locked (MeterPoller hot path); writes are
// write-locked (called from the worker thread on every parsed batch).
class NEREUS_CORE_EXPORT MmioEndpoint : public QObject {
    Q_OBJECT

public:
    // Transport kind. Thetis splits TCP into listener (accepts
    // inbound) and client (dials outbound) — NereusSDR follows suit.
    enum class Transport {
        UdpListener = 0,
        TcpListener = 1,
        TcpClient   = 2,
        Serial      = 3,
    };
    Q_ENUM(Transport)

    // Payload format. Thetis MeterManager.cs:40320-40353.
    enum class Format {
        Json = 0,
        Xml  = 1,
        Raw  = 2,
    };
    Q_ENUM(Format)

    // Data direction. From Thetis MeterManager.cs:41325-41330
    // [v2.10.3.15] — MMIODirection IN = 0, OUT = 1, BOTH = 2.
    enum class Direction {
        In   = 0,
        Out  = 1,
        Both = 2,
    };
    Q_ENUM(Direction)

    // Outbound message terminator. From Thetis MeterManager.cs:41349-41356
    // [v2.10.3.15] — MMIOTerminator NONE, CR, LF, CRLF, CUSTOM.
    enum class Terminator {
        None   = 0,
        Cr     = 1,
        Lf     = 2,
        CrLf   = 3,
        Custom = 4,
    };
    Q_ENUM(Terminator)

    explicit MmioEndpoint(QObject* parent = nullptr);
    ~MmioEndpoint() override;

    // Identity
    QUuid guid() const { return m_guid; }
    // From Thetis MeterManager.cs:41463-41470 [v2.10.3.15] — a new guid
    // drops the ID so fourChar() works it out again.
    void setGuid(const QUuid& g);

    // Thetis 4-character ID. Network endpoints hash host and port
    // (MeterManager.cs:41396, :41444), serial endpoints hash device and
    // baud plus data bits (:41461). Worked out on first use when none is
    // stored (:41484) and kept after that, so later host or port edits
    // do not change it. Thread-safe.
    QString fourChar() const;
    // Restore a persisted ID. An empty string clears it.
    void setFourChar(const QString& id);
    QString name() const { return m_name; }
    void setName(const QString& n) { m_name = n; }

    // Transport + format
    Transport transport() const { return m_transport; }
    void setTransport(Transport t) { m_transport = t; }
    Format format() const { return m_format; }
    void setFormat(Format f) { m_format = f; }

    // Common transport params — not every field applies to every
    // transport; unused ones stay at their defaults.
    QString host() const { return m_host; }
    void setHost(const QString& h) { m_host = h; }
    quint16 port() const { return m_port; }
    void setPort(quint16 p) { m_port = p; }
    QString serialDevice() const { return m_serialDevice; }
    void setSerialDevice(const QString& d) { m_serialDevice = d; }
    int serialBaud() const { return m_serialBaud; }
    void setSerialBaud(int b) { m_serialBaud = b; }

    // Direction and outbound terminator.
    Direction direction() const { return m_direction.load(); }
    void setDirection(Direction d) { m_direction.store(d); }
    Terminator terminator() const { return m_terminator.load(); }
    void setTerminator(Terminator t) { m_terminator.store(t); }
    QString customTerminator() const;
    void setCustomTerminator(const QString& t);

    // Where a UDP endpoint sends outbound messages. From Thetis
    // MeterManager.cs:41412-41413 [v2.10.3.15] — defaults 127.0.0.1:10000.
    QString udpTargetHost() const;
    void setUdpTargetHost(const QString& h);
    quint16 udpTargetPort() const { return m_udpTargetPort.load(); }
    void setUdpTargetPort(quint16 p) { m_udpTargetPort.store(p); }

    // --- Outbound queue (Thetis EnqueueOutbound / DequeueOutbound) ---
    // Adds a message. Does nothing when the direction is In. Keeps at
    // most kMaxOutbound messages, dropping the oldest. Returns true when
    // the message was queued. Thread-safe.
    bool enqueueOutbound(const QString& message);
    // Removes and returns up to max queued messages, oldest first.
    // Empty when the direction is In. Thread-safe.
    QStringList takeOutboundBatch(int max = kSendBatch);
    int outboundQueueSize() const;

    // The string sent after every outbound message.
    QString outboundTerminatorString() const;
    // Each message followed by the terminator, as ASCII bytes.
    static QByteArray composeOutbound(const QStringList& batch,
                                      const QString& terminator);
    // takeOutboundBatch(kSendBatch) composed for one send. Empty when
    // nothing is queued.
    QByteArray takeOutboundPayload();

    // --- Variable cache ---
    // Read a variable by its (already-prefixed) key. Returns an
    // invalid QVariant if the key isn't present. Thread-safe.
    QVariant value(const QString& key) const;

    // Read a variable by its raw name (no guid prefix). Internally
    // prepends the guid and delegates to value().
    QVariant valueForName(const QString& variableName) const;

    // Last time a value was written for this variable. Used for the
    // stale-value overlay in meter items.
    QDateTime lastUpdate(const QString& variableName) const;

    // Snapshot the variable names currently in the cache — used by
    // the MmioVariablePickerPopup to build its tree. Thread-safe.
    QStringList variableNames() const;

    // Merge a batch of newly-parsed values. Called by
    // ExternalVariableEngine on a queued signal from the worker
    // thread. Write-locked.
    void mergeBatch(const QHash<QString, QVariant>& batch);

    // --- Local test overrides (WD5Y overlay) ---
    // A local override is returned by value()/valueForName() in place of the
    // live reading while the helper keeps updating the underlying cache, so
    // clearing it restores the current hardware value at once. Used by the
    // WaveNode SWR Protect test; nothing is sent to the device. Thread-safe.
    void setLocalOverride(const QString& variableName, const QVariant& value);
    void clearLocalOverride(const QString& variableName);
    void clearLocalOverrides();
    bool hasLocalOverrides() const;

signals:
    // Fired when the variable set grows (new keys discovered). The
    // picker popup listens to this to refresh its tree.
    void variablesDiscovered();

private:
    // Strip the "<guid>." prefix off a stored key to get the raw
    // variable name. Returns the key unchanged if the prefix is
    // absent.
    QString stripGuidPrefix(const QString& key) const;

    QUuid    m_guid;
    QString  m_name;
    Transport m_transport{Transport::UdpListener};
    Format   m_format{Format::Json};
    // From Thetis MeterManager.cs:41410-41411 [v2.10.3.15] — a new
    // endpoint listens on 127.0.0.1:9000.
    QString  m_host{QStringLiteral("127.0.0.1")};
    quint16  m_port{9000};
    QString  m_serialDevice;
    int      m_serialBaud{9600};

    // From Thetis MeterManager.cs:41417-41419 [v2.10.3.15] — a new
    // endpoint is IN with no terminator.
    std::atomic<Direction>  m_direction{Direction::In};
    std::atomic<Terminator> m_terminator{Terminator::None};
    std::atomic<quint16>    m_udpTargetPort{10000};

    // Guards the strings below and the outbound queue; the worker
    // thread reads them while the GUI edits them.
    mutable QMutex  m_outLock;
    mutable QString m_fourChar;
    QString         m_customTerminator;
    QString         m_udpTargetHost{QStringLiteral("127.0.0.1")};
    QQueue<QString> m_outbound;

    mutable QReadWriteLock m_lock;
    QHash<QString, QVariant> m_values;
    QHash<QString, QVariant> m_localOverrides;
    QHash<QString, QDateTime> m_lastUpdate;
};

} // namespace NereusSDR
