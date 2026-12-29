// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from Longpath source: src/core/AdifLog.h [@f1d5df64]
// Martin Fischer (OE5SOS), https://github.com/oe5sos/Longpath
// Longpath is a GPLv3 fork of NereusSDR. No per-file GPL notice upstream. Original header follows.
// Modification history (NereusSDR):
//   2026-12-20 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   ADIF import, export and duplicate comparison. Uses Qt UTC and NereusSDR GreatCircle.
// --- From src/core/AdifLog.h ---
#pragma once
#include "core/NereusCoreExport.h"

// =================================================================
// src/core/AdifLog.h  (Longpath)
// =================================================================
//
// Longpath-original. Reading and rewriting the whole logbook file.
//
// NOT core/AdifParser.h. That one answers "which DXCC entities have I
// worked on this band" and keeps four fields per contact, because it
// exists to colour the band plan and is fed by importing somebody
// else's log. This one round-trips complete LogEntry records so the
// logbook window can show, correct and export them. Two readers of the
// same file format, with different jobs and different appetites.
//
// The writer rewrites the entire file. That is the right trade for a
// log of the size one operator makes — tens of thousands of records is
// a few megabytes — and it means a correction cannot leave the file
// half-updated the way an in-place edit could.
//
// =================================================================
// Modification history (Longpath):
//   2026-08-07 — Created in C++20/Qt6 for NereusSDR, AI-assisted via
//                 Anthropic Claude (Cowork), operator Martin Fischer.
// =================================================================

#include "models/LogEntry.h"

#include <QString>
#include <QVector>

namespace NereusSDR {

namespace AdifLog {

// Parse ADIF text into records. Fields this program does not model are
// kept in LogEntry::extras rather than dropped, and written back out
// untouched — see the note there for why dropping them was data loss
// and not merely untidy.
//
// Lengths are counted in BYTES of the UTF-8 file, not in QChars
// (2026-08-10). ADIF's <NAME:length> counts what is on disk, and every
// other logger counts bytes; counting UTF-16 code units mis-sliced any
// record whose NAME, QTH or COMMENT carried an umlaut. The byte
// overload is the real parser; the QString one converts and delegates.
NEREUS_CORE_EXPORT QVector<LogEntry> parse(const QByteArray& bytes);
NEREUS_CORE_EXPORT QVector<LogEntry> parse(const QString& text);

// Read the file at `path`. A missing file is not an error — it is an
// empty log, which is what a new installation has.
NEREUS_CORE_EXPORT QVector<LogEntry> read(const QString& path, QString* error = nullptr);

// Rewrite `path` with exactly these records, header included.
//
// Writes to a temporary file and renames over the original, so an
// interrupted save leaves the previous log intact instead of a
// truncated one. Losing a logbook to a crash mid-write is the kind of
// thing an operator never forgives.
NEREUS_CORE_EXPORT bool write(const QString& path, const QVector<LogEntry>& entries,
           QString* error = nullptr);

// How far two records' timestamps may differ and still be the same
// contact. Clocks disagree, and the two ends of a QSO log it seconds
// or a minute apart; the same contact re-imported from a friend's log
// or from LoTW should not double up.
//
// Two minutes rather than ten: on a contest weekend the same station
// on the same band and mode ten minutes later is very often a genuine
// second contact, and merging those would destroy data that cannot be
// recovered.
constexpr int kDuplicateToleranceMinutes = 2;

// Are these the same contact?
//
// Callsign must match. Band and mode must match when both records say
// — an import that omits BAND should not be treated as a different
// contact for that reason alone. Times must be within tolerance, or
// both absent.
NEREUS_CORE_EXPORT bool isSameQso(const LogEntry& a, const LogEntry& b);

} // namespace AdifLog
} // namespace NereusSDR
