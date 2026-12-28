// no-port-check: NereusSDR-original.
// =================================================================
// src/core/session/TxStatusMessage.h  (NereusSDR)
// =================================================================
//
// The Core's transmit status on a media connection's "tx" data channel: what
// a device needs to know of the transmitter when its control connection
// stalls. The channel is unordered and never resends, so nothing holds a
// status back; a newer one replaces a lost one.
//
// The bytes (docs/architecture/2026-09-20-remote-media-control-v1.md, "The
// transmit status"), 23 of them, integers big-endian:
//   0        kind, 3
//   1        layout version, 1
//   2 to 9   uint64 serial, from 1, one more for each message on the
//            media connection
//   10       flags (kFlag* below)
//   11 to 14 uint32 holder epoch, 0 with no holder
//   15 to 18 uint32 epoch of the receiving device's key while it is on
//   19 to 22 uint32 id of the last keying command read from that device
//
// It reports; nothing here keys, unkeys or holds anything.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-28: original implementation for NereusSDR by J.J. Boyd
//               (KG4VCF), with AI-assisted implementation via Anthropic
//               Claude Code.
// =================================================================
#pragma once

#include <QByteArray>
#include <QList>
#include <QtGlobal>

#include <optional>
#include <utility>

#include "core/NereusCoreExport.h"

namespace NereusSDR {

struct NEREUS_CORE_EXPORT TxStatusMessage {
    static constexpr quint8 kKind = 3;
    static constexpr quint8 kLayoutVersion = 1;
    static constexpr qsizetype kBytes = 23;

    static constexpr quint8 kFlagKeyed = 1u << 0;
    static constexpr quint8 kFlagEndOfOverTail = 1u << 1;
    static constexpr quint8 kFlagHeld = 1u << 2;
    static constexpr quint8 kFlagHeldHere = 1u << 3;
    static constexpr quint8 kFlagRfHeld = 1u << 4;
    static constexpr quint8 kFlagCommandAccepted = 1u << 5;
    static constexpr quint8 kFlagCommandAnswered = 1u << 6;

    /// How often a device that asked gets one with nothing changed: while
    /// the radio is keyed or one of its keying commands is this recent, and
    /// otherwise.
    static constexpr int kActiveIntervalMs = 100;
    static constexpr int kIdleIntervalMs = 1000;
    static constexpr qint64 kRecentCommandMs = 3000;

    quint64 serial{0};
    /// The radio is on the air, as txState's `keyed`.
    bool keyed{false};
    bool endOfOverTail{false};
    /// Somebody holds transmit; the receiving device does.
    bool held{false};
    bool heldHere{false};
    bool rfHeld{false};
    /// Of `commandId`: its result was sent; it was accepted (only with
    /// commandAnswered).
    bool commandAccepted{false};
    bool commandAnswered{false};
    quint32 holderEpoch{0};
    quint32 keyEpoch{0};
    quint32 commandId{0};

    QByteArray encode() const;
    /// None for another kind, layout version or length.
    static std::optional<TxStatusMessage> decode(const QByteArray& message);

    /// The same but for the serial.
    bool sameStateAs(const TxStatusMessage& other) const;
};

/// The last tx.key, tx.unkey, tx.tune or tx.twoTone the Core read from one
/// control session, and its answer. The copies of a command (its verb and
/// id again) change nothing, however late they come.
class NEREUS_CORE_EXPORT LastKeyingCommand {
public:
    /// True when it is a new command, not a copy.
    bool noteRead(const QByteArray& verb, quint32 id, qint64 nowMs);
    /// Its first answer; a copy's, or an earlier command's, is ignored.
    /// True when it was that.
    bool noteAnswered(const QByteArray& verb, quint32 id, bool accepted);

    quint32 id() const { return m_seen.isEmpty() ? 0 : m_seen.constLast().second; }
    bool isAnswered() const { return m_answered; }
    bool isAccepted() const { return m_accepted; }
    bool isRecent(qint64 nowMs) const
    {
        return !m_seen.isEmpty() && nowMs - m_readMs < TxStatusMessage::kRecentCommandMs;
    }

private:
    /// How many commands a late copy is known by.
    static constexpr int kRemembered = 32;
    QList<std::pair<QByteArray, quint32>> m_seen;   // the last one last
    qint64 m_readMs{0};
    bool m_answered{false};
    bool m_accepted{false};
};

} // namespace NereusSDR
