// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original long answers of the logging services.
#pragma once
#include "core/NereusCoreExport.h"
#include "models/LogEntry.h"

#include <QByteArray>
#include <QFile>
#include <QVector>

#include <memory>

class QTemporaryFile;

namespace NereusSDR {

// Reads the file of an answer that ServiceHttp::fetch() saved, a piece at a
// time, so that its length does not matter. For the log's thread.
class NEREUS_CORE_EXPORT AnswerFile {
public:
    enum class Written { Plain, Percent, Html }; // How its "<" are.
    // Without a file it is empty. It begins at byte `from`.
    explicit AnswerFile(std::shared_ptr<QTemporaryFile> file, qint64 from = 0, Written written = Written::Plain);
    // As plain text. Empty at the end, and when it cannot be read.
    QByteArray piece();
    bool failed() const { return m_failed; }

private:
    const std::shared_ptr<QTemporaryFile> m_kept; // It is there as long as this is.
    const qint64 m_from;
    const Written m_written;
    std::unique_ptr<QFile> m_file;
    QByteArray m_rest; // The beginning of a letter that is written with several.
    bool m_failed{false};
};

// The ADIF records in one, with the lengths counted as AdifLog::parse counts them.
class NEREUS_CORE_EXPORT AnswerRecords {
public:
    explicit AnswerRecords(AnswerFile file) : m_file(std::move(file)) {}
    // Adds the next ones, up to `most` or a few megabytes. False when there are
    // no more, or with failed() when it cannot be read.
    bool next(QVector<LogEntry>& records, int most);
    bool failed() const { return m_failed || m_file.failed(); }

private:
    bool record(QByteArray& out);
    bool more();
    AnswerFile m_file;
    QByteArray m_text;
    qsizetype m_at{0};
    bool m_ended{false};
    bool m_failed{false};
};

} // namespace NereusSDR
