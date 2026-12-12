// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original. No controller or upstream code imported.
// 2026-12-12 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
#include "HfAutoMonitor.h"

#include <QFile>
#include <QSaveFile>
#include <QTimer>
#include <utility>
#ifdef HAVE_SERIALPORT
#include <QSerialPort>
#include <QSerialPortInfo>
#endif

namespace NereusSDR {
namespace {
// Serial observations, pinned in docs/protocols/hf-auto.md.
// hexnoctal/hf-auto-tuner rs232.py:3,13-20,35-46 [@cdbca19] and
// gauthig/wb0z-ShackControl server/services/tuner.js:5,10-25 [@bce6829].
constexpr char kMarker = 0x77;
constexpr int kFrameSize = 12;
#ifdef HAVE_SERIALPORT
constexpr int kBaud = 4800;
#endif

// NereusSDR capture and polling limits. Keep even malformed inputs bounded.
constexpr qint64 kMaxFile = 1024 * 1024;
constexpr qint64 kMaxDurationMs = 10 * 60 * 1000;
constexpr qint64 kPollMs = 250;
constexpr qint64 kRequestMs = 1000;
constexpr char kSignature[] = "Nereus-HF-AUTO-1\n";
constexpr qint64 kSignatureSize = sizeof(kSignature) - 1;

bool validHex(const QByteArray& text)
{
    return !text.isEmpty() && text.size() % 2 == 0 && QByteArray::fromHex(text).toHex() == text.toLower();
}
} // namespace

void HfAutoStream::feed(QByteArrayView bytes, qint64 atMs)
{
    if (atMs - m_lastChunk >= kFreshMs) {
        m_pending.clear();
    }
    m_lastChunk = atMs;
    // A rejected candidate may contain the beginning of a good frame.
    for (const char byte : bytes) {
        if (m_pending.isEmpty() && byte != kMarker) {
            continue;
        }
        m_pending.append(byte);
        if (m_pending.size() != kFrameSize) {
            continue;
        }
        quint8 sum = 0;
        for (const char value : std::as_const(m_pending)) {
            sum += static_cast<quint8>(value);
        }
        if (sum == 0) {
            m_frame = m_pending;
            m_received = atMs;
            m_pending.clear();
        } else {
            ++m_rejected;
            const qsizetype next = m_pending.indexOf(kMarker, 1);
            m_pending.remove(0, next < 0 ? m_pending.size() : next);
        }
    }
}

std::optional<HfAutoReport> HfAutoStream::report(qint64 nowMs) const
{
    if (age(nowMs) < 0 || age(nowMs) >= kFreshMs) {
        return std::nullopt;
    }
    // Device byte positions, not radio settings. See tuner.py:12-43
    // [@cdbca19] and tuner.js:10-25,172-196 [@bce6829]. Startup and
    // setup reuse operating fields. Palstar cautions about bypass readings.
    HfAutoReport result;
    using Mode = HfAutoReport::Mode;
    const auto byte = [this](int index) { return static_cast<quint8>(m_frame.at(index)); };
    switch (byte(1)) {
    case 0: result.mode = Mode::Startup; return result;
    case 1: result.mode = Mode::Auto; break;
    case 2: result.mode = Mode::Manual; break;
    case 3: result.mode = Mode::Bypass; return result;
    case 4: result.mode = Mode::Setup; return result;
    default: return result;
    }
    result.frequencyKhz = 256 * byte(2) + byte(3);
    result.antenna = (byte(5) >> 2) & 3;
    // hexnoctal reads only byte 8. WB0Z includes the low 5 bits of byte 7
    // and masks flags on byte 9. Show only readings for which both agree.
    // A zero-power SWR can be the tuner's last held reading (Palstar
    // firmware revision summary). Never present it as a fresh measurement.
    if ((byte(7) & 0x1f) == 0) {
        result.watts = byte(8);
        const int hundredths = 256 * byte(9) + byte(10);
        if (*result.watts > 0 && byte(9) <= 3 && hundredths >= 100) {
            result.swr = hundredths / 100.0;
        }
    }
    return result;
}

HfAutoMonitor::HfAutoMonitor(QObject* parent) : QObject(parent)
{
    m_clock.start();
}

HfAutoMonitor::~HfAutoMonitor()
{
    stop();
}

QStringList HfAutoMonitor::ports()
{
    QStringList names;
#ifdef HAVE_SERIALPORT
    for (const auto& info : QSerialPortInfo::availablePorts()) {
        names.append(info.portName());
    }
#endif
    return names;
}

bool HfAutoMonitor::openSerial(const QString& name, bool serveStation)
{
    stop();
#ifdef HAVE_SERIALPORT
    if (name.isEmpty() || !ports().contains(name)) {
        m_error = tr("Serial port unavailable. Refresh the list and check the adapter.");
        return false;
    }
    if (!attachSerial(name)) { return false; }
    m_serveStation = serveStation;
    return true;
#else
    Q_UNUSED(name)
    Q_UNUSED(serveStation)
    m_error = tr("This build has no serial port support.");
    return false;
#endif
}

#ifdef HAVE_SERIALPORT
bool HfAutoMonitor::attachSerial(const QString& name)
{
    auto* serial = new QSerialPort(this);
    serial->setPortName(name);
    // 4800 8N2, rs232.py:13-20 [@cdbca19]. No commands or output path.
    if (!serial->setBaudRate(kBaud) || !serial->setDataBits(QSerialPort::Data8)
        || !serial->setParity(QSerialPort::NoParity) || !serial->setStopBits(QSerialPort::TwoStop)
        || !serial->setFlowControl(QSerialPort::NoFlowControl) || !serial->open(QIODevice::ReadOnly)) {
        m_error = tr("Could not open %1. %2").arg(name, serial->errorString());
        serial->deleteLater();
        return false;
    }
    m_serial = serial;
    m_port = name;
    m_source = Source::Desktop;
    connect(serial, &QSerialPort::readyRead, this, [this, serial] {
        if (m_serial == serial) {
            receive(serial->readAll());
        }
    });
    connect(serial, &QSerialPort::errorOccurred, this, [this, serial](QSerialPort::SerialPortError error) {
        if (m_serial == serial && error != QSerialPort::NoError) {
            const QString reason = serial->errorString();
            stop();
            m_error = tr("Serial input stopped. %1").arg(reason);
        }
    });
    return true;
}
#endif

void HfAutoMonitor::stop()
{
    m_error.clear();
    finishCapture();
#ifdef HAVE_SERIALPORT
    if (m_serial) {
        auto* serial = std::exchange(m_serial, nullptr);
        serial->close();
        serial->deleteLater();
    }
#endif
    m_port.clear();
    m_serveStation = false;
    m_replay.clear();
    m_next = 0;
    m_request = 0;
    m_sent = -1;
    m_stream = {};
    m_source = Source::Idle;
    m_clock.restart();
}

bool HfAutoMonitor::startCapture(const QString& path)
{
    if (m_source != Source::Desktop || capturing()) {
        return false;
    }
    m_error.clear();
    auto file = std::make_unique<QSaveFile>(path);
    if (!file->open(QIODevice::WriteOnly) || file->write(kSignature) != kSignatureSize) {
        m_error = tr("Could not start capture. %1").arg(file->errorString());
        return false;
    }
    m_capture = std::move(file);
    m_captureStart = m_clock.elapsed();
    // End a silent recording too. Finishing or cancelling destroys the
    // context, so an old timeout cannot affect a later capture.
    QTimer::singleShot(kMaxDurationMs, Qt::PreciseTimer, m_capture.get(), [this] { finishAtLimit(); });
    return true;
}

bool HfAutoMonitor::finishCapture()
{
    if (auto file = std::move(m_capture)) {
        if (file->pos() <= kSignatureSize) {
            m_error = tr("No bytes received. No capture saved.");
            return false;
        }
        if (!file->commit()) {
            m_error = tr("Could not save capture. %1").arg(file->errorString());
            return false;
        }
    }
    return true;
}

void HfAutoMonitor::finishAtLimit()
{
    if (finishCapture()) {
        m_error = tr("Capture saved at the time or file size limit.");
    }
}

void HfAutoMonitor::receive(const QByteArray& data)
{
    const qint64 now = m_clock.elapsed();
    m_stream.feed(data, now);
    if (!capturing() || data.isEmpty()) {
        return;
    }
    const qint64 elapsed = now - m_captureStart;
    const QByteArray line = QByteArray::number(elapsed) + ' ' + data.toHex() + '\n';
    if (elapsed > kMaxDurationMs || m_capture->pos() + line.size() > kMaxFile) {
        finishAtLimit();
    } else if (m_capture->write(line) != line.size()) {
        m_error = tr("Could not write capture. %1").arg(m_capture->errorString());
        m_capture.reset();
    }
}

bool HfAutoMonitor::replayFile(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        m_error = tr("Could not open capture. %1").arg(file.errorString());
        return false;
    }
    return replay(file.read(kMaxFile + 1), Source::Replay);
}

bool HfAutoMonitor::replay(const QByteArray& file, Source source)
{
    m_error = tr("Invalid HF-Auto capture. Check its format, duration and file size.");
    if (file.size() > kMaxFile || !file.startsWith(kSignature)) {
        return false;
    }
    QVector<Chunk> chunks;
    for (const auto& line : file.mid(kSignatureSize).split('\n')) {
        if (line.isEmpty()) {
            continue;
        }
        const qsizetype split = line.indexOf(' ');
        bool ok = false;
        const qint64 time = line.left(split).toLongLong(&ok);
        const QByteArray hex = line.mid(split + 1);
        if (split < 1 || !ok || time < 0 || time > kMaxDurationMs
            || (!chunks.isEmpty() && time < chunks.last().atMs) || !validHex(hex)) {
            return false;
        }
        chunks.append({time, QByteArray::fromHex(hex)});
    }
    if (chunks.isEmpty()) {
        return false;
    }
    stop();
    m_replay = std::move(chunks);
    m_source = source;
    advance(0);
    return true;
}

void HfAutoMonitor::demo()
{
    // Synthetic only. Split AUTO report, damaged checksum, stale gap,
    // MANUAL recovery, bypass, zero power, then end of playback.
    replay(QByteArrayLiteral("Nereus-HF-AUTO-1\n"
                             "0 7701376400\n"
                             "60 0400802a007ec1\n"
                             "1000 77013764000400802a007ec1\n"
                             "1500 77013764000400802a007e00\n"
                             "4500 77021b8a000800805a00a060\n"
                             "6000 77031b8a000800806400bc39\n"
                             "7500 770137640004008000000069\n"), Source::Demo);
}

void HfAutoMonitor::advance(qint64 now)
{
    while (m_next < m_replay.size() && m_replay[m_next].atMs <= now) {
        const Chunk& chunk = m_replay[m_next++];
        m_stream.feed(chunk.data, chunk.atMs);
    }
    if (!m_replay.isEmpty() && m_next == m_replay.size() && now - m_replay.last().atMs >= HfAutoStream::kFreshMs) {
        stop();
        m_error = tr("Replay finished.");
    }
}

void HfAutoMonitor::poll()
{
    const qint64 now = m_clock.elapsed();
    if (m_source == Source::Replay || m_source == Source::Demo) {
        advance(now);
    } else if (m_source == Source::Core && m_coreOffered
               && (m_sent < 0 || now - m_sent >= (m_request ? kRequestMs : kPollMs))) {
        emit readCore();
    }
}

QString HfAutoMonitor::snapshot() const
{
    const qint64 stamp = age();
    if (!serving() || m_source != Source::Desktop || stamp < 0 || stamp >= HfAutoStream::kFreshMs) {
        return {};
    }
    return QString::number(stamp) + QLatin1Char(' ') + QString::fromLatin1(m_stream.frame().toHex());
}

void HfAutoMonitor::offerCore(bool supported)
{
    m_coreOffered = supported;
    if (!supported && m_source == Source::Core) {
        stop();
        m_error = tr("Core input disconnected.");
    }
}

void HfAutoMonitor::chooseCore()
{
    stop();
    if (m_coreOffered) {
        m_source = Source::Core;
    } else {
        m_error = tr("No HF-Auto input offered by this Core.");
    }
}

bool HfAutoMonitor::beginRequest(quint32 id)
{
    if (id == 0 || m_source != Source::Core || !m_coreOffered) {
        return false;
    }
    m_request = id;
    m_sent = m_clock.elapsed();
    return true;
}

void HfAutoMonitor::acceptReply(quint32 id, const QString& data, bool accepted)
{
    if (!id || id != m_request || m_source != Source::Core) {
        return;
    }
    if (!accepted) {
        offerCore(false);
        return;
    }
    m_request = 0;
    m_stream = {};
    m_error = tr("Core has no fresh HF-Auto report.");
    if (data.size() > 5 + 2 * kFrameSize) {
        return;
    }
    const qint64 now = m_clock.elapsed();
    const qsizetype split = data.indexOf(QLatin1Char(' '));
    bool ok = false;
    const int ageMs = data.left(split).toInt(&ok);
    const QByteArray hex = data.mid(split + 1).toLatin1();
    if (!ok || split < 1 || split > 4 || ageMs < 0 || ageMs >= HfAutoStream::kFreshMs
        || now - m_sent >= kRequestMs || hex.size() != 2 * kFrameSize || !validHex(hex)) {
        return;
    }
    // Charge the full round trip against freshness. No shared clock required.
    m_stream.feed(QByteArray::fromHex(hex), m_sent - ageMs);
    if (m_stream.report(now)) {
        m_error.clear();
    }
}
} // namespace NereusSDR
