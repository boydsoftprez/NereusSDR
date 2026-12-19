// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 J.J. Boyd (KG4VCF)
// no-port-check: NereusSDR-original.
// =================================================================
// src/gui/recordings/LocalMicClipRecorder.cpp  (NereusSDR)
// =================================================================
//
// See LocalMicClipRecorder.h.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-19 - Adjust the local copy and its level indication.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-11-16 - New for NereusSDR by J.J. Boyd (KG4VCF), with AI-assisted
//                 implementation via Anthropic Claude Code. Recording plan
//                 Task 12.
// =================================================================

#include "gui/recordings/LocalMicClipRecorder.h"

#include <QDir>
#include <QFile>
#include <QLoggingCategory>
#include <QPointer>
#include <QTimer>

#include <algorithm>
#include <cmath>

#include "core/AudioEngine.h"
#include "core/LogCategories.h"
#include "core/Resampler.h"
#include "core/recordings/AudioFileWriter.h"

namespace NereusSDR {

namespace {

// Samples taken from the source at a time; within the resampler's block.
constexpr int kChunk = 2048;
// Room for one resampled chunk at any rate up to 4x below 48 kHz.
constexpr int kOutSlack = 4096;
// How fast the level falls back between peaks, per poll.
constexpr float kLevelFall = 0.6f;
// A recorded message on the air should be as loud as speech, but the clip is
// taken from the microphone before the transmit preamp, so a quiet microphone
// gives a whisper on the air. Every finished clip is brought up to this peak
// once, here, and then keeps that level whatever the panel gain does.
constexpr float kClipTargetPeak = 0.5f;    // about -6 dBFS
constexpr float kClipMinPeak = 0.001f;     // below this it is room noise: leave it
constexpr float kClipMaxGain = 63.0f;      // never more than about +36 dB

// Scales a finished clip's 16-bit PCM in place (the format this recorder
// writes: 48 kHz mono, canonical WAV). Returns false only if the file cannot
// be read or its layout is not what the writer made.
bool normalizeClipFile(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadWrite)) {
        return false;
    }
    QByteArray all = file.readAll();
    if (all.size() < 44 || all.mid(0, 4) != "RIFF" || all.mid(8, 4) != "WAVE") {
        return false;
    }
    qint64 dataOffset = -1;
    qint64 dataLength = 0;
    int pos = 12;
    while (pos + 8 <= all.size()) {
        const QByteArray id = all.mid(pos, 4);
        const uchar* lenBytes = reinterpret_cast<const uchar*>(all.constData() + pos + 4);
        const quint32 length = quint32(lenBytes[0]) | (quint32(lenBytes[1]) << 8)
                             | (quint32(lenBytes[2]) << 16) | (quint32(lenBytes[3]) << 24);
        if (id == "data") {
            dataOffset = pos + 8;
            dataLength = length;
            break;
        }
        pos += 8 + int(length) + int(length & 1u);
    }
    if (dataOffset < 0 || dataLength < 2 || dataOffset + dataLength > all.size()) {
        return false;
    }
    auto* samples = reinterpret_cast<qint16*>(all.data() + dataOffset);
    const qint64 count = dataLength / 2;
    int peak = 0;
    for (qint64 i = 0; i < count; ++i) {
        const int value = std::abs(int(samples[i]));
        if (value > peak) {
            peak = value;
        }
    }
    const float peakLevel = float(peak) / 32768.0f;
    if (peakLevel < kClipMinPeak || peakLevel >= kClipTargetPeak) {
        return true;
    }
    const float gain = std::min(kClipMaxGain, kClipTargetPeak / peakLevel);
    for (qint64 i = 0; i < count; ++i) {
        const long value = std::lround(float(samples[i]) * gain);
        samples[i] = qint16(std::clamp<long>(value, -32768, 32767));
    }
    if (!file.seek(dataOffset) || file.write(all.constData() + dataOffset, dataLength) != dataLength) {
        return false;
    }
    qInfo(lcRecordings) << "voice message clip brought up:" << peakLevel << "->" << kClipTargetPeak
                        << "gain" << gain;
    return true;
}

class EngineClipSource final : public MicClipSource {
public:
    explicit EngineClipSource(AudioEngine* engine) : m_engine(engine) {}
    ~EngineClipSource() override { close(); }
    void open() override
    {
        if (m_engine != nullptr) {
            m_engine->setTxMicClipTap(true);
        }
    }
    void close() override
    {
        if (m_engine != nullptr) {
            m_engine->setTxMicClipTap(false);
        }
    }
    int read(float* dst, int n) override { return m_engine ? m_engine->drainTxMicClipTap(dst, n) : 0; }
    int sampleRateHz() const override
    {
        return m_engine ? m_engine->txMicClipTapRateHz() : LocalMicClipRecorder::kSampleRateHz;
    }

private:
    // The engine may go first at shutdown (it is the model's).
    QPointer<AudioEngine> m_engine;
};

}  // namespace

std::unique_ptr<MicClipSource> MicClipSource::forAudioEngine(AudioEngine* engine)
{
    return std::make_unique<EngineClipSource>(engine);
}

LocalMicClipRecorder::LocalMicClipRecorder(std::unique_ptr<MicClipSource> source, QObject* parent)
    : QObject(parent), m_source(std::move(source))
{
    m_timer = new QTimer(this);
    m_timer->setInterval(kPollMs);
    connect(m_timer, &QTimer::timeout, this, &LocalMicClipRecorder::pump);
    m_in.resize(static_cast<size_t>(kChunk));
}

LocalMicClipRecorder::~LocalMicClipRecorder()
{
    closeSource();
}

qint64 LocalMicClipRecorder::elapsedMs() const
{
    return m_frames * 1000 / kSampleRateHz;
}

void LocalMicClipRecorder::closeSource()
{
    m_timer->stop();
    if (m_source) {
        m_source->close();
    }
}

void LocalMicClipRecorder::start(int recordDb)
{
    cancel();
    if (!m_dir) {
        m_dir = std::make_unique<QTemporaryDir>();
    }
    if (!m_dir->isValid() || !m_source) {
        qCWarning(lcRecordings) << "no folder for a voice message clip";
        emit failed(cannotWriteReason());
        return;
    }
    ++m_clips;
    m_path = QDir(m_dir->path()).filePath(QStringLiteral("Voice message %1.wav").arg(m_clips));
    QString error;
    m_writer = AudioFileWriter::open(m_path, AudioFileSpec{AudioFileFormat::Wav, kSampleRateHz, 1, 0}, &error);
    if (!m_writer) {
        qCWarning(lcRecordings) << "cannot write a voice message clip at" << m_path << error;
        emit failed(cannotWriteReason());
        return;
    }
    // From Thetis setup.cs:36590 [v2.10.3.15] — PCInputGain is a linear
    // recording factor. Convert the applet's dB once for this message.
    const int db = std::clamp(recordDb, kMinRecordDb, kMaxRecordDb);
    m_recordGain = db == 0 ? 1.0f : std::pow(10.0f, static_cast<float>(db) / 20.0f);
    m_frames = 0;
    m_sourceRate = 0;
    m_resampler.reset();
    m_level = 0.0f;
    m_recording = true;
    m_source->open();
    m_timer->start();
    emit levelChanged(m_level);
}

void LocalMicClipRecorder::cancel()
{
    if (!m_recording) {
        return;
    }
    m_recording = false;
    closeSource();
    m_writer.reset();
    QFile::remove(m_path);
    m_level = 0.0f;
    emit levelChanged(m_level);
}

void LocalMicClipRecorder::stop()
{
    if (!m_recording) {
        return;
    }
    pump();
    if (m_recording) {
        finish();
    }
}

void LocalMicClipRecorder::pump()
{
    if (!m_recording || !m_source) {
        return;
    }
    float peak = 0.0f;
    for (;;) {
        const int got = m_source->read(m_in.data(), kChunk);
        if (got <= 0) {
            break;
        }
        // From Thetis clsAudioRecordPlayback.cs:2238-2274 [v2.10.3.15] —
        // input gain belongs to the recorded copy. Here the WAV writer
        // already limits PCM to full scale after any resampling.
        for (int i = 0; i < got; ++i) {
            float& sample = m_in[static_cast<size_t>(i)];
            if (m_recordGain != 1.0f) {
                sample *= m_recordGain;
            }
            peak = std::max(peak, std::abs(sample));
        }
        const int rate = m_source->sampleRateHz();
        if (rate != m_sourceRate) {
            m_sourceRate = rate;
            m_resampler.reset();
            if (rate > 0 && rate != kSampleRateHz) {
                m_resampler = std::make_unique<Resampler>(static_cast<double>(rate),
                                                          static_cast<double>(kSampleRateHz), kChunk);
                m_out.resize(static_cast<size_t>(std::ceil(static_cast<double>(kChunk) * kSampleRateHz / rate))
                             + kOutSlack);
            }
        }
        if (m_resampler) {
            const int made = m_resampler->processInto(m_in.data(), got, m_out.data(), static_cast<int>(m_out.size()));
            writeSamples(m_out.data(), made);
        } else {
            writeSamples(m_in.data(), got);
        }
        if (!m_recording) {
            return;   // the 2 minutes are up
        }
    }
    m_level = std::max(std::min(peak, 1.0f), m_level * kLevelFall);
    emit levelChanged(m_level);
}

void LocalMicClipRecorder::writeSamples(const float* samples, int count)
{
    constexpr qint64 kMaxFrames = kMaxMs * kSampleRateHz / 1000;
    const int take = static_cast<int>(std::min<qint64>(count, kMaxFrames - m_frames));
    if (take > 0) {
        if (!m_writer->write(samples, take)) {
            qCWarning(lcRecordings) << "a voice message clip could not be written at" << m_path;
            m_recording = false;
            closeSource();
            m_writer.reset();
            QFile::remove(m_path);
            emit failed(cannotWriteReason());
            return;
        }
        m_frames += take;
    }
    if (m_frames >= kMaxFrames) {
        finish();
    }
}

void LocalMicClipRecorder::finish()
{
    m_recording = false;
    closeSource();
    const bool written = m_writer && m_writer->finish();
    m_writer.reset();
    m_level = 0.0f;
    emit levelChanged(m_level);
    if (!written) {
        qCWarning(lcRecordings) << "a voice message clip could not be finished at" << m_path;
        QFile::remove(m_path);
        emit failed(cannotWriteReason());
        return;
    }
    if (m_frames == 0) {
        QFile::remove(m_path);
        emit failed(nothingHeardReason());
        return;
    }
    if (!normalizeClipFile(m_path)) {
        qCWarning(lcRecordings) << "a voice message clip could not be levelled at" << m_path;
    }
    emit finished(m_path, elapsedMs());
}

}  // namespace NereusSDR
