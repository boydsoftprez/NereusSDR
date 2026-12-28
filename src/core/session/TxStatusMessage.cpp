// no-port-check: NereusSDR-original.
// =================================================================
// src/core/session/TxStatusMessage.cpp  (NereusSDR)
// =================================================================
//
// See TxStatusMessage.h.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-28: original implementation for NereusSDR by J.J. Boyd
//               (KG4VCF), with AI-assisted implementation via Anthropic
//               Claude Code.
// =================================================================
#include "core/session/TxStatusMessage.h"

#include <QtEndian>

namespace NereusSDR {

namespace {

constexpr qsizetype kSerialAt = 2;
constexpr qsizetype kFlagsAt = 10;
constexpr qsizetype kHolderEpochAt = 11;
constexpr qsizetype kKeyEpochAt = 15;
constexpr qsizetype kCommandIdAt = 19;

} // namespace

QByteArray TxStatusMessage::encode() const
{
    QByteArray out(kBytes, '\0');
    char* const bytes = out.data();
    bytes[0] = static_cast<char>(kKind);
    bytes[1] = static_cast<char>(kLayoutVersion);
    qToBigEndian<quint64>(serial, bytes + kSerialAt);
    quint8 flags = 0;
    if (keyed) { flags |= kFlagKeyed; }
    if (endOfOverTail) { flags |= kFlagEndOfOverTail; }
    if (held) { flags |= kFlagHeld; }
    if (heldHere) { flags |= kFlagHeldHere; }
    if (rfHeld) { flags |= kFlagRfHeld; }
    if (commandAccepted) { flags |= kFlagCommandAccepted; }
    if (commandAnswered) { flags |= kFlagCommandAnswered; }
    bytes[kFlagsAt] = static_cast<char>(flags);
    qToBigEndian<quint32>(holderEpoch, bytes + kHolderEpochAt);
    qToBigEndian<quint32>(keyEpoch, bytes + kKeyEpochAt);
    qToBigEndian<quint32>(commandId, bytes + kCommandIdAt);
    return out;
}

std::optional<TxStatusMessage> TxStatusMessage::decode(const QByteArray& message)
{
    if (message.size() != kBytes || static_cast<quint8>(message.at(0)) != kKind
        || static_cast<quint8>(message.at(1)) != kLayoutVersion) {
        return std::nullopt;
    }
    const char* const bytes = message.constData();
    const quint8 flags = static_cast<quint8>(bytes[kFlagsAt]);
    TxStatusMessage status;
    status.serial = qFromBigEndian<quint64>(bytes + kSerialAt);
    status.keyed = (flags & kFlagKeyed) != 0;
    status.endOfOverTail = (flags & kFlagEndOfOverTail) != 0;
    status.held = (flags & kFlagHeld) != 0;
    status.heldHere = (flags & kFlagHeldHere) != 0;
    status.rfHeld = (flags & kFlagRfHeld) != 0;
    status.commandAccepted = (flags & kFlagCommandAccepted) != 0;
    status.commandAnswered = (flags & kFlagCommandAnswered) != 0;
    status.holderEpoch = qFromBigEndian<quint32>(bytes + kHolderEpochAt);
    status.keyEpoch = qFromBigEndian<quint32>(bytes + kKeyEpochAt);
    status.commandId = qFromBigEndian<quint32>(bytes + kCommandIdAt);
    return status;
}

bool TxStatusMessage::sameStateAs(const TxStatusMessage& other) const
{
    return keyed == other.keyed && endOfOverTail == other.endOfOverTail && held == other.held
        && heldHere == other.heldHere && rfHeld == other.rfHeld
        && commandAccepted == other.commandAccepted && commandAnswered == other.commandAnswered
        && holderEpoch == other.holderEpoch && keyEpoch == other.keyEpoch
        && commandId == other.commandId;
}

bool LastKeyingCommand::noteRead(const QByteArray& verb, quint32 id, qint64 nowMs)
{
    const std::pair<QByteArray, quint32> command(verb, id);
    if (id == 0 || m_seen.contains(command)) {
        return false;
    }
    m_seen.append(command);
    if (m_seen.size() > kRemembered) {
        m_seen.removeFirst();
    }
    m_readMs = nowMs;
    m_answered = false;
    m_accepted = false;
    return true;
}

bool LastKeyingCommand::noteAnswered(const QByteArray& verb, quint32 id, bool accepted)
{
    if (m_answered || m_seen.isEmpty()
        || m_seen.constLast() != std::pair<QByteArray, quint32>(verb, id)) {
        return false;
    }
    m_answered = true;
    m_accepted = accepted;
    return true;
}

} // namespace NereusSDR
