// no-port-check: NereusSDR-original. The wire layouts here are the ones our
// own P1RadioConnection, P2RadioConnection and codecs send and read; file
// names in comments point at those.
// =================================================================
// tests/tools/nereus_stand_in_radio.cpp  (NereusSDR)
// =================================================================
//
// One stand-in radio, run until it is stopped, for checking controls in the
// real app with no radio. Built by name only:
//
//   cmake --build build --target nereus_stand_in_radio
//   nereus_stand_in_radio --model anvelina|g2|7000|hl2 [--protocol 1|2]
//                         [--swr N] [--gain DB] [--offset DB] [--max W]
//                         [--control FILE] [--seconds N]
//
// It listens on 127.0.0.1 port 1024 (Protocol 2: 1024 to 1041) and on no
// other address, never broadcasts, and answers only what reaches it there.
// The address is not an option, on purpose.
//
// Receive: a carrier every 25 kHz (strongest on each 100 kHz) and noise, at
// true frequencies, so tuning moves them. Transmit: forward and reflected
// power follow the drive byte, the transmit I/Q and the antenna match:
//   dBm = 10 log10((0.8 * drive / 255)^2 / 0.05) + gain + 10 log10(mean |IQ|^2)
// which is the app's own drive formula (TransmitModel::computeAudioVolume)
// turned round, held at --max watts. The gain is the app's default for the
// model and band unless --gain sets one; --offset is added to either, so a
// radio that needs PA calibration can be had.
//
// Not simulated: PureSignal feedback (the paired stream carries noise),
// wideband, the HL2's I2C bus, receive audio sent to the radio.
//
// Commands, on the console or as lines added to the --control file:
//   swr 2.5 | gain 50.5 | gain auto | offset -1.5 | max 120 | digin 0
//   ptt on|off (the radio's own PTT, held or let go)
//   silent on|off (stop answering, as a radio that lost power) | status | quit
//
// Modification history (NereusSDR):
//   2026-12-26: ptt on|off. J.J. Boyd (KG4VCF), with AI-assisted
//               implementation via Anthropic Claude Code.
//   2026-12-25: Created for release checks. J.J. Boyd (KG4VCF), with
//               AI-assisted implementation via Anthropic Claude Code.
// =================================================================

#include "core/HpsdrModel.h"
#include "core/PaGainProfile.h"
#include "core/PaTelemetryScaling.h"
#include "fakes/P1FakeRadio.h"
#include "fakes/P2FakeRadio.h"
#include "models/Band.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QStringList>
#include <QTime>
#include <QTimer>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <numbers>
#include <random>
#include <string>
#include <thread>
#include <vector>

using namespace NereusSDR;

namespace {

constexpr quint16 kRadioPort = 1024;
constexpr int kTickMs = 5;
constexpr int kHostGoneMs = 2000;       // the radio's own watchdog
constexpr int kMaxDdc = 7;
constexpr double kCarrierStepHz = 25000.0;
constexpr int kMaxCarriers = 9;
constexpr double kPhaseWordHz = 122880000.0 / 4294967296.0;

struct Model {
    const char* option;
    const char* name;
    HPSDRModel model;
    int defaultProtocol;
    bool p1;
    bool p2;
    int p1Board;             // discovery byte 10 (RadioDiscovery::parseP1Reply)
    int p2Board;             // discovery byte 11, an HPSDRHW value
    int firmware;
    int firmwareBeta;
    int receivers;           // 0 = not reported
    double maxWatts;
    double fallbackGainDb;   // where the app has no default gain for a band
};

constexpr std::array<Model, 4> kModels{{
    {"anvelina", "Anvelina PRO III", HPSDRModel::ANVELINAPRO3, 2, true, true, 10, 5, 22, 14, 5, 130.0, 50.0},
    {"g2", "ANAN-G2", HPSDRModel::ANAN_G2, 2, false, true, 0, 10, 27, 0, 0, 130.0, 50.0},
    {"7000", "ANAN-7000DLE", HPSDRModel::ANAN7000D, 2, true, true, 10, 5, 21, 0, 0, 130.0, 50.0},
    // Full drive gives about 5 W: 11.07 dBm + 25.9 dB.
    {"hl2", "Hermes Lite 2", HPSDRModel::HERMESLITE, 1, true, false, 6, 0, 74, 2, 4, 6.5, 25.9},
}};

void say(const QString& text)
{
    const QByteArray line =
        (QTime::currentTime().toString(QStringLiteral("HH:mm:ss.zzz")) + QStringLiteral("  ") + text
         + QLatin1Char('\n')).toUtf8();
    std::fwrite(line.constData(), 1, static_cast<std::size_t>(line.size()), stdout);
    std::fflush(stdout);
}

quint32 be32(const QByteArray& bytes, int at)
{
    const auto* b = reinterpret_cast<const quint8*>(bytes.constData()) + at;
    return (quint32(b[0]) << 24) | (quint32(b[1]) << 16) | (quint32(b[2]) << 8) | quint32(b[3]);
}

quint8 u8(const QByteArray& bytes, int at) { return static_cast<quint8>(bytes.at(at)); }

void put16(quint8* at, quint16 value)
{
    at[0] = static_cast<quint8>(value >> 8);
    at[1] = static_cast<quint8>(value & 0xFF);
}

void put24(quint8* at, double value)
{
    const auto v = static_cast<qint32>(std::lround(std::clamp(value, -1.0, 1.0) * 8388607.0));
    at[0] = static_cast<quint8>((v >> 16) & 0xFF);
    at[1] = static_cast<quint8>((v >> 8) & 0xFF);
    at[2] = static_cast<quint8>(v & 0xFF);
}

QString onOff(bool on) { return on ? QStringLiteral("on") : QStringLiteral("off"); }

QString outputs(int mask, int count, int firstNumber)
{
    QStringList on;
    for (int i = 0; i < count; ++i) {
        if ((mask >> i) & 1) { on << QString::number(firstNumber + i); }
    }
    return on.isEmpty() ? QStringLiteral("none on") : on.join(QLatin1Char(' ')) + QStringLiteral(" on");
}

// Carriers at true frequencies plus noise, as one receiver sees them.
class ReceivedBand {
public:
    void tune(double centerHz, int rateHz)
    {
        if (centerHz == m_center && rateHz == m_rate) { return; }
        m_center = centerHz;
        m_rate = rateHz;
        m_carriers.clear();
        const double half = 0.46 * rateHz;
        const auto nearest = static_cast<qint64>(std::llround(centerHz / kCarrierStepHz));
        for (int k = 0; k < kMaxCarriers; ++k) {
            const qint64 n = nearest + ((k % 2) ? (k + 1) / 2 : -(k / 2));
            const double offset = static_cast<double>(n) * kCarrierStepHz - centerHz;
            if (n <= 0 || std::abs(offset) > half) { continue; }
            const double dbfs = (n % 4 == 0) ? -50.0 : (n % 2 == 0) ? -65.0 : -80.0;
            // A signal above the tuned frequency turns the other way on the
            // wire; FFTEngine swaps I and Q for the display.
            m_carriers.push_back({{std::pow(10.0, dbfs / 20.0), 0.0},
                std::polar(1.0, -2.0 * std::numbers::pi * offset / rateHz)});
        }
    }

    std::complex<double> next(bool carriers = true)
    {
        m_seed = m_seed * 1664525u + 1013904223u;
        std::complex<double> sum = noise()[m_seed >> 18];
        for (Carrier& c : m_carriers) {
            if (carriers) { sum += c.value; }
            c.value *= c.step;
        }
        return sum;
    }

private:
    struct Carrier {
        std::complex<double> value;
        std::complex<double> step;
    };
    static const std::vector<std::complex<double>>& noise()
    {
        static const std::vector<std::complex<double>> table = [] {
            std::mt19937 engine(20261225);
            std::normal_distribution<double> gauss(0.0, std::pow(10.0, -88.0 / 20.0));
            std::vector<std::complex<double>> made(16384);
            for (auto& value : made) { value = {gauss(engine), gauss(engine)}; }
            return made;
        }();
        return table;
    }
    double m_center{-1.0};
    int m_rate{0};
    quint32 m_seed{1};
    std::vector<Carrier> m_carriers;
};

class StandInRadio : public QObject {
public:
    StandInRadio(const Model& model, int protocol) : m_model(model), m_protocol(protocol) {}

    bool start()
    {
        if (m_protocol == 1) {
            m_p1.setListenPort(kRadioPort);
            m_p1.setAutoStreamEnabled(false);
            m_p1.setKeepLogs(false);
            m_p1.setDiscoveryReply(p1DiscoveryReply());
            m_p1.setEp2Observer([this](const QByteArray& frame) {
                // On the fake's thread; the state below is the main thread's.
                QMetaObject::invokeMethod(this, [this, frame] { onEp2(frame); },
                                          Qt::QueuedConnection);
            });
            m_p1.start();
            if (m_p1.localPort() != kRadioPort) { return false; }
        } else {
            m_p2.setKeepLogs(false);
            m_p2.setDiscoveryReply(p2DiscoveryReply());
            m_p2.setDatagramObserver([this](int offset, const QByteArray& data) {
                onP2(offset, data);
            });
            // The fake's default address is 127.0.0.1; named here so nobody
            // has to look.
            if (!m_p2.start(QHostAddress(QHostAddress::LocalHost), kRadioPort)) { return false; }
        }
        m_clock.start();
        m_timer.setTimerType(Qt::PreciseTimer);
        connect(&m_timer, &QTimer::timeout, this, [this] { tick(); });
        m_timer.start(kTickMs);
        return true;
    }

    void stop()
    {
        m_timer.stop();
        m_p1.stop();
        m_p2.stop();
    }

    bool command(const QString& line)
    {
        const QStringList words = line.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (words.isEmpty() || words.first().startsWith(QLatin1Char('#'))) { return true; }
        const QString name = words.first().toLower();
        const QString value = words.value(1).toLower();
        bool number = false;
        const double v = value.toDouble(&number);
        if (name == QLatin1String("quit")) {
            QCoreApplication::quit();
        } else if (name == QLatin1String("status")) {
            for (auto it = m_shown.constBegin(); it != m_shown.constEnd(); ++it) {
                say(QStringLiteral("  %1: %2").arg(it.key(), it.value()));
            }
            describe();
        } else if (name == QLatin1String("swr") && number && v >= 1.0) {
            m_swr = v;
            describe();
        } else if (name == QLatin1String("gain") && (number || value == QLatin1String("auto"))) {
            m_gainDb = number ? v : std::nan("");
            describe();
        } else if (name == QLatin1String("offset") && number) {
            m_offsetDb = v;
            describe();
        } else if (name == QLatin1String("max") && number && v > 0.0) {
            m_maxWatts = v;
            describe();
        } else if (name == QLatin1String("digin") && number) {
            m_digitalInputs = static_cast<int>(v) & 0x1F;
            say(QStringLiteral("set  digital inputs %1").arg(m_digitalInputs));
        } else if (name == QLatin1String("ptt")
                   && (value == QLatin1String("on") || value == QLatin1String("off"))) {
            m_ptt = value == QLatin1String("on");
            say(QStringLiteral("set  ptt ") + onOff(m_ptt));
        } else if (name == QLatin1String("silent")
                   && (value == QLatin1String("on") || value == QLatin1String("off"))) {
            m_silent = value == QLatin1String("on");
            if (m_silent) { m_p1.goSilent(); } else { m_p1.resume(); }
            say(QStringLiteral("set  silent ") + onOff(m_silent));
        } else {
            say(QStringLiteral("not understood: ") + line);
            return false;
        }
        return true;
    }

    void describe() const
    {
        say(QStringLiteral("set  swr %1, gain %2, offset %3 dB, at most %4 W")
                .arg(m_swr, 0, 'f', 2)
                .arg(std::isnan(m_gainDb) ? QStringLiteral("auto (%1 dB)").arg(gainDb(), 0, 'f', 1)
                                          : QStringLiteral("%1 dB").arg(m_gainDb, 0, 'f', 1))
                .arg(m_offsetDb, 0, 'f', 1)
                .arg(m_maxWatts, 0, 'f', 0));
    }

    double m_swr{1.2};
    double m_gainDb{std::nan("")};
    double m_offsetDb{0.0};
    double m_maxWatts{0.0};

private:
    // ---- what the app sends --------------------------------------------

    void show(const QString& what, const QString& value)
    {
        QString& shown = m_shown[what];
        if (shown == value) { return; }
        shown = value;
        say(what + QStringLiteral(": ") + value);
    }

    static QString mhz(double hz) { return QStringLiteral("%1 MHz").arg(hz / 1e6, 0, 'f', 6); }

    void setKeyed(bool keyed)
    {
        if (keyed && !m_keyed) {
            m_iqPower = 0.0;
            m_iqSum = 0.0;
            m_iqCount = 0;
        }
        m_keyed = keyed;
        show(QStringLiteral("transmit"), keyed ? QStringLiteral("KEYED") : QStringLiteral("not keyed"));
    }

    void setRunning(bool running)
    {
        if (running && !m_running) {
            m_clock.restart();
            m_iqDue.fill(0.0);
            m_micDue = 0.0;
            m_statusDueMs = 0;
        }
        m_running = running;
        show(QStringLiteral("app"), running ? QStringLiteral("running the radio")
                                            : QStringLiteral("not connected"));
        if (!running) { setKeyed(false); }
    }

    void noteTxIq(double i, double q)
    {
        m_iqSum += i * i + q * q;
        if (++m_iqCount >= 480) {   // 10 ms on Protocol 1, 2.5 ms on Protocol 2
            m_iqPower = m_iqSum / m_iqCount;
            m_iqSum = 0.0;
            m_iqCount = 0;
        }
    }

    // Protocol 2 (P2CodecOrionMkII.cpp). offset: from the port the general
    // command goes to.
    void onP2(int offset, const QByteArray& d)
    {
        if (m_silent) { return; }
        m_sinceHost.start();
        if (offset == 0 && d.size() == 60 && u8(d, 4) == 0x00) {
            m_paEnabled = (u8(d, 58) & 1) != 0;
            show(QStringLiteral("PA"), m_paEnabled ? QStringLiteral("enabled") : QStringLiteral("disabled"));
        } else if (offset == 1 && d.size() == 1444) {
            QStringList list;
            for (int i = 0; i < kMaxDdc; ++i) {
                m_enabled[i] = ((u8(d, 7) >> i) & 1) != 0;
                m_rateHz[i] = 1000 * ((u8(d, 18 + i * 6) << 8) | u8(d, 19 + i * 6));
                if (m_enabled[i]) {
                    list << QStringLiteral("%1 at %2 kHz").arg(i).arg(m_rateHz[i] / 1000);
                }
            }
            m_sync = u8(d, 1363);
            show(QStringLiteral("receivers (DDC)"),
                 list.isEmpty() ? QStringLiteral("none") : list.join(QStringLiteral(", ")));
        } else if (offset == 2 && d.size() == 60) {
            m_cwEnabled = (u8(d, 5) & 0x02) != 0;
            show(QStringLiteral("CW keyer"), onOff(m_cwEnabled));
        } else if (offset == 3 && d.size() == 1444) {
            m_txHz = be32(d, 329) * kPhaseWordHz;
            m_drive = u8(d, 345);
            m_cwDown = (u8(d, 5) & 0x07) != 0;
            show(QStringLiteral("transmit frequency"), mhz(m_txHz));
            show(QStringLiteral("drive"), QString::number(m_drive));
            for (int i = 0; i < kMaxDdc; ++i) {
                m_rxHz[i] = be32(d, 9 + i * 4) * kPhaseWordHz;
                if (m_enabled[i]) {
                    show(QStringLiteral("receiver frequency, DDC %1").arg(i), mhz(m_rxHz[i]));
                }
            }
            show(QStringLiteral("open collector outputs"), outputs(u8(d, 1401) >> 1, 7, 1));
            if (m_model.model == HPSDRModel::ANVELINAPRO3) {
                show(QStringLiteral("Anvelina DX outputs"), outputs(u8(d, 1397) >> 1, 4, 7));
            }
            show(QStringLiteral("speaker amplifier"),
                 (u8(d, 1400) & 0x02) ? QStringLiteral("muted") : QStringLiteral("on"));
            show(QStringLiteral("receive attenuators"),
                 QStringLiteral("%1 dB, %2 dB").arg(u8(d, 1443)).arg(u8(d, 1442)));
            showAlex(be32(d, 1432), be32(d, 1428));
            setRunning((u8(d, 4) & 0x01) != 0);
            setKeyed((u8(d, 4) & 0x02) != 0 && m_running);
        } else if (offset == 5 && d.size() == 1444) {
            for (int s = 0; s < 240; ++s) {
                const int at = 4 + s * 6;
                noteTxIq(sample24(d, at), sample24(d, at + 3));
            }
        }
    }

    static double sample24(const QByteArray& d, int at)
    {
        const auto raw = static_cast<qint32>((quint32(u8(d, at)) << 24) | (quint32(u8(d, at + 1)) << 16)
                                             | (quint32(u8(d, at + 2)) << 8));
        return raw / 2147483648.0;
    }

    static QString antenna(quint32 word)
    {
        const quint32 bits = (word >> 24) & 0x07;
        return bits == 1 ? QStringLiteral("ANT1") : bits == 2 ? QStringLiteral("ANT2")
             : bits == 4 ? QStringLiteral("ANT3") : QStringLiteral("none");
    }

    void showAlex(quint32 alex0, quint32 alex1)
    {
        const QString receiveOnly = (alex0 & (1u << 10)) ? QStringLiteral("EXT2")
            : (alex0 & (1u << 9)) ? QStringLiteral("EXT1")
            : (alex0 & (1u << 8)) ? QStringLiteral("XVTR") : QStringLiteral("none");
        show(QStringLiteral("antenna"),
             QStringLiteral("receive %1, transmit %2, receive-only input %3, bypass relay %4")
                 .arg(antenna(alex0), antenna(alex1), receiveOnly,
                      onOff((alex0 & ((1u << 11) | (1u << 14))) != 0)));
        show(QStringLiteral("transmit relay"), onOff((alex0 & (1u << 27)) != 0));
    }

    // Protocol 1 (P1CodecStandard.cpp, P1CodecHl2.cpp).
    void onEp2(const QByteArray& f)
    {
        if (m_silent) { return; }
        m_sinceHost.start();
        for (const int base : {11, 523}) { onP1Command(f.mid(base, 5)); }
        for (const int zone : {16, 528}) {
            for (int s = 0; s < 63; ++s) {
                const int at = zone + s * 8 + 4;
                if (m_cwEnabled) {
                    m_cwDown = (u8(f, at + 1) & 0x01) != 0;
                    continue;
                }
                noteTxIq(static_cast<qint16>((u8(f, at) << 8) | u8(f, at + 1)) / 32768.0,
                         static_cast<qint16>((u8(f, at + 2) << 8) | u8(f, at + 3)) / 32768.0);
            }
        }
    }

    void onP1Command(const QByteArray& c)
    {
        const bool hl2 = m_model.model == HPSDRModel::HERMESLITE;
        const int address = u8(c, 0) & 0xFE;
        setKeyed((u8(c, 0) & 0x01) != 0 && m_running);
        switch (address) {
        case 0x00: {
            m_p1Receivers = std::clamp(((u8(c, 4) >> 3) & 0x0F) + 1, 1, kMaxDdc);
            const int rate = 48000 << (u8(c, 1) & 0x03);
            for (int i = 0; i < kMaxDdc; ++i) {
                m_rateHz[i] = rate;
                m_enabled[i] = i < m_p1Receivers;
            }
            show(QStringLiteral("receivers (DDC)"),
                 QStringLiteral("%1 at %2 kHz").arg(m_p1Receivers).arg(rate / 1000));
            show(QStringLiteral("open collector outputs"), outputs(u8(c, 2) >> 1, 7, 1));
            static const std::array<QString, 4> kReceiveOnly{QStringLiteral("none"),
                QStringLiteral("EXT2"), QStringLiteral("EXT1"), QStringLiteral("XVTR")};
            show(QStringLiteral("antenna"),
                 QStringLiteral("ANT%1, receive-only input %2, bypass relay %3")
                     .arg((u8(c, 4) & 0x03) + 1)
                     .arg(kReceiveOnly[(u8(c, 3) >> 5) & 0x03], onOff((u8(c, 3) & 0x80) != 0)));
            break;
        }
        case 0x02:
            m_txHz = be32(c, 1);
            show(QStringLiteral("transmit frequency"), mhz(m_txHz));
            break;
        case 0x04: case 0x06: case 0x08: case 0x0A: case 0x0C: case 0x0E: case 0x10: {
            const int ddc = address / 2 - 2;
            m_rxHz[ddc] = be32(c, 1);
            if (ddc < m_p1Receivers) {
                show(QStringLiteral("receiver frequency, DDC %1").arg(ddc), mhz(m_rxHz[ddc]));
            }
            break;
        }
        case 0x12:
            m_drive = u8(c, 1);
            m_paEnabled = hl2 ? (u8(c, 2) & 0x08) != 0 : (u8(c, 3) & 0x80) == 0;
            show(QStringLiteral("drive"), QString::number(m_drive));
            show(QStringLiteral("PA"), m_paEnabled ? QStringLiteral("enabled") : QStringLiteral("disabled"));
            break;
        case 0x14:
            show(QStringLiteral("receive attenuator"),
                 QStringLiteral("code %1").arg(u8(c, 4) & 0x3F));
            break;
        case 0x1E:
            m_cwEnabled = (u8(c, 1) & 0x01) != 0;
            show(QStringLiteral("CW keyer"), onOff(m_cwEnabled));
            break;
        case 0x26:
            if (m_model.model == HPSDRModel::ANVELINAPRO3) {
                show(QStringLiteral("Anvelina DX outputs"), outputs(u8(c, 1) >> 1, 4, 7));
            }
            break;
        default:
            break;
        }
    }

    // ---- the PA ---------------------------------------------------------

    double gainDb() const
    {
        if (!std::isnan(m_gainDb)) { return m_gainDb; }
        const double gain = defaultPaGainsForBand(m_model.model, bandFromFrequency(m_txHz));
        return gain >= 99.5 ? m_model.fallbackGainDb : gain;   // 100 = no default
    }

    double forwardWatts() const
    {
        const double level = m_cwEnabled ? (m_cwDown ? 1.0 : 0.0) : m_iqPower;
        if (!m_keyed || !m_paEnabled || m_drive <= 0 || level <= 1e-9) { return 0.0; }
        const double volts = 0.8 * m_drive / 255.0;
        const double dbm = 10.0 * std::log10(volts * volts / 0.05 * level) + gainDb() + m_offsetDb;
        return std::min(std::pow(10.0, dbm / 10.0) / 1000.0, m_maxWatts);
    }

    // The coupler count the app reads as `watts`.
    quint16 forwardCount(double watts) const
    {
        int low = 0;
        int high = 4095;
        while (low < high) {
            const int middle = (low + high) / 2;
            if (scaleFwdPowerWatts(m_model.model, static_cast<quint16>(middle)) < watts) {
                low = middle + 1;
            } else {
                high = middle;
            }
        }
        return watts > 0.0 ? static_cast<quint16>(low) : 0;
    }

    // RadioModel.cpp scaleRevPowerWatts turned round (its own three numbers
    // per model; the function is private to that file).
    quint16 reflectedCount(double watts) const
    {
        const bool hl2 = m_model.model == HPSDRModel::HERMESLITE;
        const double bridge = hl2 ? 1.5 : 0.15;
        const double reference = hl2 ? 3.3 : 5.0;
        const int offset = hl2 ? 6 : 28;
        if (watts <= 0.0) { return 0; }
        return static_cast<quint16>(std::clamp(
            std::lround(std::sqrt(watts * bridge) / reference * 4095.0) + offset, 0L, 4095L));
    }

    struct Readings {
        quint16 forward, reflected, exciter, userAdc0, userAdc1, supply;
    };

    Readings readings()
    {
        const double forward = forwardWatts();
        const double rho = (m_swr - 1.0) / (m_swr + 1.0);
        const double reflected = forward * rho * rho;
        if (std::abs(forward - m_shownWatts) > 0.03 * std::max(m_shownWatts, 0.5)
            && (forward == 0.0 || !m_sinceWatts.isValid() || m_sinceWatts.elapsed() > 200)) {
            m_shownWatts = forward;
            m_sinceWatts.start();
            say(QStringLiteral("power: forward %1 W, reflected %2 W")
                    .arg(forward, 0, 'f', 2).arg(reflected, 0, 'f', 2));
        }
        Readings r{};
        r.forward = forwardCount(forward);
        r.reflected = reflectedCount(reflected);
        if (m_model.model == HPSDRModel::HERMESLITE) {
            r.exciter = 1005;      // 30 C (scaleHermesLiteTempCelsius)
            // Amps through convertToAmps' HL2 chain, 12 V at 40 percent.
            const double amps = forward / (12.0 * 0.4);
            r.userAdc0 = static_cast<quint16>(std::min(4095.0,
                amps * (1000.0 / 1270.0) * 0.04 * 50.0 / 3.26 * 4096.0));
        } else {
            r.exciter = static_cast<quint16>(m_keyed ? 60 + m_drive * 4 : 0);
            r.userAdc0 = 540;      // 13.8 V (convertToVolts)
            // 360 mV + 120 mV per amp, CalibrationController's defaults.
            const double amps = 0.5 + forward / (13.8 * 0.5);
            r.userAdc1 = static_cast<quint16>(std::min(4095.0, (360.0 + 120.0 * amps) / 5000.0 * 4095.0));
        }
        r.supply = 2543;           // 13.8 V (RadioConnection::convertSupplyVolts)
        return r;
    }

    // ---- what the radio sends -------------------------------------------

    void tick()
    {
        if (m_protocol == 1) { setRunning(m_p1.isRunning() && !m_silent); }
        if (m_running && m_sinceHost.isValid() && m_sinceHost.elapsed() > kHostGoneMs) {
            say(QStringLiteral("the app stopped sending; the radio goes back to idle"));
            m_p1.dropClient();
            m_p2.dropClient();
            m_sinceHost.invalidate();
            setRunning(false);
        }
        // Time passed, but never more than 100 ms of it at once.
        const double seconds = std::min(m_clock.nsecsElapsed() / 1e9, 0.1);
        m_clock.restart();
        if (!m_running || m_silent) { return; }
        if (m_protocol == 1) { streamP1(seconds); } else { streamP2(seconds); }
    }

    void streamP2(double seconds)
    {
        for (int ddc = 0; ddc < kMaxDdc; ++ddc) {
            if (!m_enabled[ddc] || m_rateHz[ddc] <= 0) { continue; }
            // A receiver folded into DDC 0's packets sends none of its own
            // (P2RadioConnection::processIqPacket).
            if (ddc != 0 && m_enabled[0] && ((m_sync >> ddc) & 1)) { continue; }
            std::vector<int> streams{ddc};
            if (ddc == 0) {
                for (int j = 1; j < kMaxDdc; ++j) {
                    if ((m_sync >> j) & 1) { streams.push_back(j); }
                }
            }
            for (const int s : streams) { m_bands[s].tune(m_rxHz[s], m_rateHz[ddc]); }
            m_iqDue[ddc] += seconds * m_rateHz[ddc] * static_cast<double>(streams.size()) / 238.0;
            while (m_iqDue[ddc] >= 1.0) {
                m_iqDue[ddc] -= 1.0;
                QByteArray iq(1428, '\0');
                auto* b = reinterpret_cast<quint8*>(iq.data());
                for (int n = 0; n < 238; ++n) {
                    const int s = streams[static_cast<std::size_t>(n) % streams.size()];
                    const std::complex<double> v = m_bands[s].next(streams.size() == 1);
                    put24(b + n * 6, v.real());
                    put24(b + n * 6 + 3, v.imag());
                }
                m_p2.sendDdcSamples(ddc, iq);
            }
        }
        // The app's transmit pump runs on these.
        m_micDue += seconds * 48000.0 / 64.0;
        for (; m_micDue >= 1.0; m_micDue -= 1.0) { m_p2.sendMic(QByteArray(128, '\0')); }

        m_statusDueMs -= seconds * 1000.0;
        if (m_statusDueMs <= 0.0) {
            m_statusDueMs = m_keyed ? 5.0 : 50.0;
            const Readings r = readings();
            QByteArray body(56, '\0');
            auto* b = reinterpret_cast<quint8*>(body.data());
            b[0] = m_keyed && m_cwEnabled && m_cwDown ? 0x80 : 0x00;
            put16(b + 2, r.exciter);
            put16(b + 10, r.forward);
            put16(b + 18, r.reflected);
            put16(b + 45, r.supply);
            put16(b + 51, r.userAdc1);
            put16(b + 53, r.userAdc0);
            b[55] = static_cast<quint8>(m_digitalInputs);
            if (m_ptt) { b[0] |= 0x01; }
            m_p2.sendStatusBody(body);
        }
    }

    void streamP1(double seconds)
    {
        const int slot = 6 * m_p1Receivers + 2;
        const int perSubframe = 504 / slot;
        const int rate = m_rateHz[0] > 0 ? m_rateHz[0] : 48000;
        for (int i = 0; i < m_p1Receivers; ++i) { m_bands[i].tune(m_rxHz[i], rate); }
        m_iqDue[0] += seconds * rate / (2.0 * perSubframe);
        QList<QByteArray> frames;
        const Readings r = readings();
        while (m_iqDue[0] >= 1.0) {
            m_iqDue[0] -= 1.0;
            QByteArray frame(1032, '\0');
            auto* b = reinterpret_cast<quint8*>(frame.data());
            for (const int base : {11, 523}) {
                quint8* c = b + base;
                c[0] = static_cast<quint8>((m_p1Status << 3) | (m_ptt ? 1 : 0));
                if (m_p1Status == 0) {
                    c[1] = static_cast<quint8>((m_digitalInputs & 0x0F) << 1);
                    c[4] = static_cast<quint8>(m_model.firmware);
                } else if (m_p1Status == 1) {
                    put16(c + 1, r.exciter);
                    put16(c + 3, r.forward);
                } else if (m_p1Status == 2) {
                    put16(c + 1, r.reflected);
                    put16(c + 3, r.userAdc0);
                } else if (m_p1Status == 3) {
                    put16(c + 1, r.userAdc1);
                    put16(c + 3, r.supply);
                }
                m_p1Status = (m_p1Status + 1) % 5;
                for (int s = 0; s < perSubframe; ++s) {
                    for (int i = 0; i < m_p1Receivers; ++i) {
                        const std::complex<double> v = m_bands[i].next();
                        put24(c + 5 + s * slot + i * 6, v.real());
                        put24(c + 5 + s * slot + i * 6 + 3, v.imag());
                    }
                }
            }
            frames.append(frame);
        }
        if (!frames.isEmpty()) { m_p1.sendEp6(std::move(frames)); }
    }

    // ---- discovery (RadioDiscovery.cpp parseP1Reply, parseP2Reply) -------

    // A locally administered address no real radio has.
    void putMac(QByteArray& reply, int at) const
    {
        const std::array<quint8, 6> mac{0x02, 0x53, 0x49, static_cast<quint8>(m_protocol), 0x00,
                                        static_cast<quint8>(m_model.model)};
        for (int i = 0; i < 6; ++i) { reply[at + i] = static_cast<char>(mac[static_cast<std::size_t>(i)]); }
    }

    QByteArray p1DiscoveryReply() const
    {
        QByteArray reply(60, '\0');
        reply[0] = static_cast<char>(0xEF);
        reply[1] = static_cast<char>(0xFE);
        reply[2] = 0x02;
        putMac(reply, 3);
        reply[9] = static_cast<char>(m_model.firmware);
        reply[10] = static_cast<char>(m_model.p1Board);
        const bool hl2 = m_model.model == HPSDRModel::HERMESLITE;
        reply[hl2 ? 19 : 20] = static_cast<char>(m_model.receivers);
        if (hl2) { reply[21] = static_cast<char>(m_model.firmwareBeta); }
        return reply;
    }

    QByteArray p2DiscoveryReply() const
    {
        QByteArray reply(60, '\0');
        reply[4] = 0x02;
        putMac(reply, 5);
        reply[11] = static_cast<char>(m_model.p2Board);
        reply[12] = 39;
        reply[13] = static_cast<char>(m_model.firmware);
        reply[20] = static_cast<char>(m_model.receivers);
        reply[23] = static_cast<char>(m_model.firmwareBeta);
        return reply;
    }

    const Model& m_model;
    const int m_protocol;
    Test::P1FakeRadio m_p1;
    Test::P2FakeRadio m_p2;
    QTimer m_timer;
    QElapsedTimer m_clock;
    QElapsedTimer m_sinceHost;
    QMap<QString, QString> m_shown;

    bool m_silent{false};
    bool m_ptt{false};
    bool m_running{false};
    bool m_keyed{false};
    bool m_paEnabled{true};
    bool m_cwEnabled{false};
    bool m_cwDown{false};
    int m_drive{0};
    int m_sync{0};
    int m_p1Receivers{1};
    int m_p1Status{0};
    int m_digitalInputs{0};
    double m_txHz{0.0};
    std::array<double, kMaxDdc> m_rxHz{};
    std::array<int, kMaxDdc> m_rateHz{};
    std::array<bool, kMaxDdc> m_enabled{};
    std::array<ReceivedBand, kMaxDdc> m_bands;
    std::array<double, kMaxDdc> m_iqDue{};
    double m_micDue{0.0};
    double m_statusDueMs{0.0};
    double m_iqPower{0.0};
    double m_iqSum{0.0};
    int m_iqCount{0};
    double m_shownWatts{0.0};
    QElapsedTimer m_sinceWatts;
};

} // namespace

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("A stand-in radio on 127.0.0.1 only, for checking the app with no radio."));
    parser.addHelpOption();
    const auto option = [&parser](const char* name, const char* help, const char* value,
                                  const char* fallback = "") {
        parser.addOption({QString::fromLatin1(name), QString::fromLatin1(help),
                          QString::fromLatin1(value), QString::fromLatin1(fallback)});
    };
    option("model", "anvelina, g2, 7000 or hl2.", "name", "anvelina");
    option("protocol", "1 or 2; without it, the model's own.", "number");
    option("swr", "Antenna SWR.", "ratio", "1.2");
    option("gain", "PA gain in dB; without it, the app's default for the band.", "dB");
    option("offset", "Added to the gain, for a radio that needs PA calibration.", "dB", "0");
    option("max", "The most power the PA makes, in watts.", "watts");
    option("control", "A text file; each line added to it is run as a command.", "file");
    option("seconds", "Stop by itself after this long.", "number");
    parser.process(app);

    const QString wanted = parser.value(QStringLiteral("model")).toLower();
    const auto model = std::find_if(kModels.begin(), kModels.end(), [&wanted](const Model& m) {
        return wanted == QLatin1String(m.option);
    });
    if (model == kModels.end()) {
        std::fprintf(stderr, "Unknown model. Use anvelina, g2, 7000 or hl2.\n");
        return 2;
    }
    const int protocol = parser.isSet(QStringLiteral("protocol"))
        ? parser.value(QStringLiteral("protocol")).toInt() : model->defaultProtocol;
    if ((protocol != 1 || !model->p1) && (protocol != 2 || !model->p2)) {
        std::fprintf(stderr, "The %s does not have that protocol.\n", model->name);
        return 2;
    }

    StandInRadio radio(*model, protocol);
    radio.m_swr = std::max(1.0, parser.value(QStringLiteral("swr")).toDouble());
    radio.m_offsetDb = parser.value(QStringLiteral("offset")).toDouble();
    radio.m_maxWatts = model->maxWatts;
    if (parser.isSet(QStringLiteral("gain"))) {
        radio.m_gainDb = parser.value(QStringLiteral("gain")).toDouble();
    }
    if (parser.value(QStringLiteral("max")).toDouble() > 0.0) {
        radio.m_maxWatts = parser.value(QStringLiteral("max")).toDouble();
    }
    if (!radio.start()) {
        std::fprintf(stderr, "127.0.0.1 port %d is in use. Is another stand-in radio running?\n",
                     int(kRadioPort));
        return 3;
    }
    say(QStringLiteral("%1, Protocol %2, on 127.0.0.1 port %3 only, process %4")
            .arg(QString::fromLatin1(model->name)).arg(protocol).arg(kRadioPort)
            .arg(QCoreApplication::applicationPid()));
    radio.describe();

    // The console. The reading thread blocks for good, so the process ends
    // through _Exit below rather than waiting for it.
    std::thread([&radio] {
        std::string line;
        while (std::getline(std::cin, line)) {
            QMetaObject::invokeMethod(&radio, [&radio, text = QString::fromStdString(line)] {
                radio.command(text);
            }, Qt::QueuedConnection);
        }
    }).detach();

    // The control file: lines already there at the start are not run.
    QFile control(parser.value(QStringLiteral("control")));
    qint64 controlRead = control.fileName().isEmpty() ? 0 : control.size();
    QTimer controlTimer;
    QObject::connect(&controlTimer, &QTimer::timeout, &radio, [&] {
        // Asked afresh: a closed QFile keeps the size it saw first.
        const qint64 size = QFileInfo(control.fileName()).size();
        if (size < controlRead) { controlRead = 0; }
        if (size == controlRead || !control.open(QIODevice::ReadOnly)) { return; }
        control.seek(controlRead);
        const QByteArray added = control.readAll();
        control.close();
        // A line still being written waits for its end.
        const qsizetype whole = added.lastIndexOf('\n') + 1;
        controlRead += whole;
        for (const QByteArray& line : added.left(whole).split('\n')) {
            radio.command(QString::fromUtf8(line).trimmed());
        }
    });
    if (!control.fileName().isEmpty()) { controlTimer.start(200); }

    const int seconds = parser.value(QStringLiteral("seconds")).toInt();
    if (seconds > 0) { QTimer::singleShot(seconds * 1000, &app, &QCoreApplication::quit); }

    const int result = app.exec();
    controlTimer.stop();
    radio.stop();
    say(QStringLiteral("stopped"));
    std::_Exit(result);
}
