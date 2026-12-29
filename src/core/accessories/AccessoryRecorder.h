// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original recording format, moved out of
// HfAutoMonitor so the WaveNode meter uses the same one.
// 2026-12-25 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
#pragma once

#include "core/NereusCoreExport.h"

#include <QByteArray>
#include <QString>
#include <QVector>
#include <functional>
#include <memory>
#include <optional>

class QSaveFile;

namespace NereusSDR {

struct AccessoryChunk {
    qint64 atMs;
    QByteArray data;
};

// The bytes an accessory sent, kept as they came in. The file is one
// signature line, then a line for each chunk: milliseconds since the start,
// one space and the bytes in hexadecimal.
class NEREUS_CORE_EXPORT AccessoryRecorder {
public:
    static constexpr qint64 kMaxFile = 1024 * 1024;
    static constexpr qint64 kMaxDurationMs = 10 * 60 * 1000;

    AccessoryRecorder();
    ~AccessoryRecorder();

    // atLimit runs once if the recording is still open at the time limit.
    bool start(const QString& path, const QByteArray& signature, qint64 nowMs,
               std::function<void()> atLimit, QString* error);
    bool active() const { return bool(m_file); }
    void append(qint64 nowMs, const QByteArray& data, QString* error);
    bool finish(QString* error);
    void finishAtLimit(QString* error);

    // No value for a wrong signature, a damaged line or an empty recording.
    static std::optional<QVector<AccessoryChunk>> read(const QByteArray& file,
                                                       const QByteArray& signature);

private:
    friend class HfAutoTest;
    std::unique_ptr<QSaveFile> m_file;
    qint64 m_start = 0;
    qint64 m_empty = 0;
};

} // namespace NereusSDR
