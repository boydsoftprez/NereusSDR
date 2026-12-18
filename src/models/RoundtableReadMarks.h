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
// v1.md, "Turn id, message id and opening id"). So one id a room is enough
// for each mark: every message at or below it is read (or cleared).
//
// Both marks only move forward. They live in one AppSettings value,
// Roundtable/ChatReadMarks (SettingsScope OperatorLocal: this computer's
// own), as a compact JSON object {roomId: [readThrough, clearedThrough,
// usedMs]}, the kMaxRooms rooms used most recently.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-18 - Saved read point and Clear for the Roundtable chat.
//                Brian Sutton (W4KZO), AI-assisted via Claude Code / Opus 5.5.

#pragma once

#include "core/NereusCoreExport.h"

#include <QString>

namespace NereusSDR::RoundtableReadMarks {

/// This computer's own (SettingsScope OperatorLocal).
inline constexpr const char* kSettingsKey = "Roundtable/ChatReadMarks";
/// Rooms kept; the least recently used goes first.
inline constexpr int kMaxRooms = 200;

/// Whether this computer has a read mark for the room yet.
NEREUS_CORE_EXPORT bool hasReadMark(const QString& roomId);
/// The newest message id read in the room, or 0 when none.
NEREUS_CORE_EXPORT qint64 readThrough(const QString& roomId);
/// The newest message id cleared from the room, or 0 when none.
NEREUS_CORE_EXPORT qint64 clearedThrough(const QString& roomId);

/// Moves the read mark up to `messageId` (never back). True when it moved.
NEREUS_CORE_EXPORT bool markRead(const QString& roomId, qint64 messageId);
/// Clears the room through `messageId` (never back), which also reads it.
/// True when either mark moved.
NEREUS_CORE_EXPORT bool clearThrough(const QString& roomId, qint64 messageId);

} // namespace NereusSDR::RoundtableReadMarks
