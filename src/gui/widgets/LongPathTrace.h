// no-port-check: NereusSDR-original. Bounded GUI input trace for offline playback.
// Modification history (NereusSDR):
//   2026-12-14 - Keep ingress and presentation deadlines in queue captures.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-14 - J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
#pragma once

#include <QDataStream>
#include <QElapsedTimer>
#include <QFile>
#include <QVector>
#include <cmath>

namespace NereusSDR::LongPathTrace {

constexpr quint32 kMagic = 0x4c505431; // LPT1, big endian
constexpr quint32 kQueueMagic = 0x4c505432; // LPT2 includes owner and due offsets
constexpr int kMaxFrames = 900;
constexpr int kMaxBins = 4096;
constexpr qint64 kMaxTimeUs = 60000000;

struct Frame {
    qint64 us;
    qint32 span;
    qint32 low;
    qint32 high;
    QVector<float> bins;
    qint64 ownerUs = -1;
    qint64 dueUs = 0;
};

inline void write(QIODevice& device, const QVector<Frame>& frames)
{
    QDataStream out(&device);
    out.setFloatingPointPrecision(QDataStream::SinglePrecision);
    const bool queue = !frames.isEmpty() && frames.first().ownerUs >= 0;
    out << (queue ? kQueueMagic : kMagic) << quint32(frames.size());
    for (const auto& f : frames) {
        out << f.us << f.span << f.low << f.high << quint32(f.bins.size());
        if (queue) { out << f.ownerUs << f.dueUs; }
        for (float dbm : f.bins) { out << dbm; }
    }
}

inline QVector<Frame> read(QIODevice& device)
{
    QDataStream in(&device);
    in.setFloatingPointPrecision(QDataStream::SinglePrecision);
    quint32 magic = 0, count = 0;
    in >> magic >> count;
    if ((magic != kMagic && magic != kQueueMagic) || count < 2 || count > kMaxFrames) { return {}; }
    QVector<Frame> frames;
    qint64 previous = 0;
    for (quint32 i = 0; i < count; ++i) {
        Frame f{};
        quint32 n = 0;
        in >> f.us >> f.span >> f.low >> f.high >> n;
        if (in.status() != QDataStream::Ok || n < 2 || n > kMaxBins
            || (i == 0 && f.us != 0) || f.us < previous || f.us > kMaxTimeUs
            || f.span < 2000 || f.span > 40000 || f.low < -100000 || f.high > 100000
            || f.low >= f.high) { return {}; }
        if (magic == kQueueMagic) {
            in >> f.ownerUs >> f.dueUs;
            if (f.ownerUs < f.us || f.ownerUs > kMaxTimeUs + 2000000
                || (i && f.ownerUs < frames.last().ownerUs)
                || f.dueUs < -kMaxTimeUs || f.dueUs > kMaxTimeUs + 4000000) { return {}; }
        }
        f.bins.resize(n);
        for (float& value : f.bins) {
            in >> value;
            if (in.status() != QDataStream::Ok || !std::isfinite(value)
                || std::abs(value) > 1000.f) { return {}; }
        }
        previous = f.us;
        frames.append(std::move(f));
    }
    if (!in.atEnd()) { return {}; }
    return frames;
}

// Single GUI-thread capture. Finish timing before doing any file I/O.
class Recorder {
public:
    explicit Recorder(const QString& path) : m_path(path) {}
    bool active() const { return !m_path.isEmpty(); }
    bool append(int span, int low, int high, const QVector<float>& bins)
    {
        if (!active()) { return true; }
        const qint64 us = m_clock.isValid() ? m_clock.nsecsElapsed() / 1000 : 0;
        if (!m_clock.isValid()) { m_clock.start(); }
        return appendFrame({us, span, low, high, bins});
    }
    bool appendFrame(Frame frame)
    {
        if (!active()) { return true; }
        if (frame.us <= kMaxTimeUs && frame.bins.size() <= kMaxBins) {
            m_frames.append(std::move(frame));
            if (m_frames.size() < kMaxFrames) { return true; }
        }
        QFile file(m_path);
        m_path.clear();
        QVector<Frame> frames;
        frames.swap(m_frames);
        if (frames.size() < 2 || !file.open(QIODevice::WriteOnly | QIODevice::NewOnly,
                                           QFile::ReadOwner | QFile::WriteOwner)) { return false; }
        write(file, frames);
        return file.flush() && file.error() == QFileDevice::NoError;
    }
private:
    QString m_path;
    QElapsedTimer m_clock;
    QVector<Frame> m_frames;
};

} // namespace NereusSDR::LongPathTrace
