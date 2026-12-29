// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original.
// 2026-12-25 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
#include "AccessoryRecorder.h"

#include <QCoreApplication>
#include <QSaveFile>
#include <QTimer>
#include <utility>

namespace NereusSDR {
namespace {
QString text(const char* source)
{
    return QCoreApplication::translate("AccessoryRecorder", source);
}

bool validHex(const QByteArray& hex)
{
    return !hex.isEmpty() && hex.size() % 2 == 0 && QByteArray::fromHex(hex).toHex() == hex.toLower();
}
} // namespace

AccessoryRecorder::AccessoryRecorder() = default;
AccessoryRecorder::~AccessoryRecorder() = default;

bool AccessoryRecorder::start(const QString& path, const QByteArray& signature, qint64 nowMs,
                              std::function<void()> atLimit, QString* error)
{
    error->clear();
    auto file = std::make_unique<QSaveFile>(path);
    if (!file->open(QIODevice::WriteOnly) || file->write(signature) != signature.size()) {
        *error = text("Could not start capture. %1").arg(file->errorString());
        return false;
    }
    m_file = std::move(file);
    m_start = nowMs;
    m_empty = signature.size();
    // End a silent recording too. Finishing or cancelling destroys the
    // context, so an old timeout cannot affect a later capture.
    QTimer::singleShot(kMaxDurationMs, Qt::PreciseTimer, m_file.get(), std::move(atLimit));
    return true;
}

bool AccessoryRecorder::finish(QString* error)
{
    if (auto file = std::move(m_file)) {
        if (file->pos() <= m_empty) {
            *error = text("No bytes received. No capture saved.");
            return false;
        }
        if (!file->commit()) {
            *error = text("Could not save capture. %1").arg(file->errorString());
            return false;
        }
    }
    return true;
}

void AccessoryRecorder::finishAtLimit(QString* error)
{
    if (finish(error)) {
        *error = text("Capture saved at the time or file size limit.");
    }
}

void AccessoryRecorder::append(qint64 nowMs, const QByteArray& data, QString* error)
{
    if (!m_file || data.isEmpty()) {
        return;
    }
    const qint64 elapsed = nowMs - m_start;
    const QByteArray line = QByteArray::number(elapsed) + ' ' + data.toHex() + '\n';
    if (elapsed > kMaxDurationMs || m_file->pos() + line.size() > kMaxFile) {
        finishAtLimit(error);
    } else if (m_file->write(line) != line.size()) {
        *error = text("Could not write capture. %1").arg(m_file->errorString());
        m_file.reset();
    }
}

std::optional<QVector<AccessoryChunk>> AccessoryRecorder::read(const QByteArray& file,
                                                               const QByteArray& signature)
{
    if (file.size() > kMaxFile || !file.startsWith(signature)) {
        return std::nullopt;
    }
    QVector<AccessoryChunk> chunks;
    for (const auto& line : file.mid(signature.size()).split('\n')) {
        if (line.isEmpty()) {
            continue;
        }
        const qsizetype split = line.indexOf(' ');
        bool ok = false;
        const qint64 time = line.left(split).toLongLong(&ok);
        const QByteArray hex = line.mid(split + 1);
        if (split < 1 || !ok || time < 0 || time > kMaxDurationMs
            || (!chunks.isEmpty() && time < chunks.last().atMs) || !validHex(hex)) {
            return std::nullopt;
        }
        chunks.append({time, QByteArray::fromHex(hex)});
    }
    if (chunks.isEmpty()) {
        return std::nullopt;
    }
    return chunks;
}
} // namespace NereusSDR
