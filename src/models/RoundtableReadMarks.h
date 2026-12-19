// no-port-check: NereusSDR-original.
// =================================================================
// src/models/RoundtableReadMarks.h  (NereusSDR)
// =================================================================
//
// How far this computer has read and cleared each Roundtable room's
// messages, kept between launches.
//
// Message ids are whole numbers chosen by the server, unique across the
// server and increasing with time (docs/architecture/2026-10-23-roundtable-
// v1.md, "Turn id, message id and opening id"). Every message at or below a
// mark is read (or cleared). A newer row may have been read first.
//
// Both marks only move forward. They live in one AppSettings value,
// Roundtable/ChatReadMarks (SettingsScope OperatorLocal: this computer's
// own), as a compact JSON object {roomId: [readThrough, clearedThrough,
// usedMs, optional readAheadIds]}, the kMaxRooms rooms updated most recently.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-19 - Keep read gaps across launches and bound the saved IDs.
//                J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-18 - Saved read point and Clear for the Roundtable chat.
//                Brian Sutton (W4KZO), AI-assisted via Claude Code / Opus 5.5.

#pragma once

#include "core/NereusCoreExport.h"

#include <QSet>
#include <QString>

namespace NereusSDR::RoundtableReadMarks {

/// This computer's own (SettingsScope OperatorLocal).
inline constexpr const char* kSettingsKey = "Roundtable/ChatReadMarks";
/// Rooms kept. The one with the oldest update goes first.
inline constexpr int kMaxRooms = 200;

struct ReadPoint {
    bool exists = false;
    qint64 read = 0;
    qint64 cleared = 0;
    QSet<qint64> ahead;
};

/// Decode all marks together, once per message list.
NEREUS_CORE_EXPORT ReadPoint readPoint(const QString& roomId);

/// Whether this computer has a read mark for the room yet.
NEREUS_CORE_EXPORT bool hasReadMark(const QString& roomId);
/// The newest message id read in the room, or 0 when none.
NEREUS_CORE_EXPORT qint64 readThrough(const QString& roomId);
/// The newest message id cleared from the room, or 0 when none.
NEREUS_CORE_EXPORT qint64 clearedThrough(const QString& roomId);

/// Remember rows read above an unread gap as well as the contiguous mark.
/// A point at zero distinguishes a first unread arrival from a first visit.
NEREUS_CORE_EXPORT bool markRead(const QString& roomId, qint64 messageId,
                                 const QSet<qint64>& ahead = {});
/// Clears the room through `messageId` (never back), which also reads it.
/// True when either mark moved.
NEREUS_CORE_EXPORT bool clearThrough(const QString& roomId, qint64 messageId);

} // namespace NereusSDR::RoundtableReadMarks
