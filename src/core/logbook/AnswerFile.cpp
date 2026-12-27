// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original long answers of the logging services.
#include "AnswerFile.h"

#include "core/AdifLog.h"

#include <QTemporaryFile>

#include <algorithm>

namespace NereusSDR {
namespace {

constexpr qint64 kPieceBytes = 256 * 1024;
constexpr qsizetype kOnceBytes = 4 * 1024 * 1024;    // Of records at a time.
constexpr qsizetype kLongestField = 1024 * 1024;     // No field of a contact is as long.
constexpr qsizetype kLongestRecord = 16 * 1024 * 1024;

} // namespace

AnswerFile::AnswerFile(std::shared_ptr<QTemporaryFile> file, qint64 from, Written written)
    : m_kept(std::move(file)), m_from(from), m_written(written)
{
}

QByteArray AnswerFile::piece()
{
    if (m_failed || !m_kept) { return {}; }
    if (!m_file) {
        m_file = std::make_unique<QFile>(m_kept->fileName());
        m_failed = !m_file->open(QIODevice::ReadOnly) || !m_file->seek(m_from);
        if (m_failed) { return {}; }
    }
    const QByteArray read = m_file->read(kPieceBytes);
    m_failed = m_file->error() != QFileDevice::NoError;
    if (m_failed) { return {}; }
    if (m_written == Written::Plain) { return read; }
    QByteArray text = std::exchange(m_rest, {}) + read;
    if (!read.isEmpty()) {
        // "%3C" or "&quot;" may go on in the next piece.
        const qsizetype longest = m_written == Written::Percent ? 2 : 5;
        const qsizetype mark = text.lastIndexOf(m_written == Written::Percent ? '%' : '&');
        if (mark >= 0 && text.size() - mark <= longest && text.indexOf(';', mark) < 0) {
            m_rest = text.mid(mark);
            text.truncate(mark);
        }
    }
    if (m_written == Written::Percent) {
        text = QByteArray::fromPercentEncoding(text);
    } else {
        text.replace("&lt;", "<").replace("&gt;", ">").replace("&quot;", "\"").replace("&#039;", "'").replace("&amp;", "&");
    }
    return text.isEmpty() && !read.isEmpty() ? piece() : text;
}

bool AnswerRecords::more()
{
    if (m_ended) { return false; }
    const QByteArray piece = m_file.piece();
    m_ended = piece.isEmpty();
    m_text += piece;
    return !m_ended;
}

bool AnswerRecords::record(QByteArray& out)
{
    qsizetype start = -1;
    qsizetype at = m_at;
    while (true) {
        if (start < 0 && at > kPieceBytes) {
            m_text.remove(0, at);
            at = 0;
        }
        if (start >= 0 && at - start > kLongestRecord) {
            m_failed = true;
            return false;
        }
        const qsizetype open = m_text.indexOf('<', at);
        const qsizetype close = open < 0 ? -1 : m_text.indexOf('>', open);
        if (close < 0) {
            if (open < 0) { at = m_text.size(); }
            if (open >= 0 && m_text.size() - open > kLongestField) {
                at = open + 1;
                continue;
            }
            if (more()) { continue; }
            // The last record may lack its end.
            out = start < 0 ? QByteArray() : m_text.mid(start);
            m_at = m_text.size();
            return start >= 0 && !failed();
        }
        const QByteArray name = m_text.mid(open + 1, close - open - 1);
        if (name.compare("EOR", Qt::CaseInsensitive) == 0) {
            at = close + 1;
            if (start < 0) { continue; }
            out = m_text.mid(start, at - start);
            m_at = at;
            return true;
        }
        if (name.compare("EOH", Qt::CaseInsensitive) == 0) { // What came before it is not a contact.
            start = -1;
            at = close + 1;
            continue;
        }
        const QList<QByteArray> parts = name.split(':');
        bool ok = false;
        const int length = parts.size() < 2 ? -1 : parts.at(1).toInt(&ok);
        const bool field = ok && length >= 0 && length <= kLongestField;
        if (field && length > m_text.size() - close - 1 && more()) { continue; }
        at = close + 1;
        if (!field || length > m_text.size() - at) { continue; }
        if (start < 0) { start = open; }
        at += length;
    }
}

bool AnswerRecords::next(QVector<LogEntry>& records, int most)
{
    qsizetype bytes = 0;
    QByteArray one;
    for (int count = 0; count < most && bytes < kOnceBytes; ++count) {
        if (!record(one)) { return false; }
        bytes += one.size();
        records += AdifLog::parse(one);
    }
    return true;
}

} // namespace NereusSDR
