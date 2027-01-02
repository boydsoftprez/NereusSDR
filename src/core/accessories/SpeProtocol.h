// =================================================================
// src/core/accessories/SpeProtocol.h  (NereusSDR-native)
// =================================================================
// SPE Expert 1.5K-FA remote-display protocol. No Thetis equivalent.
//
// Source: proto.h and main.c of "spe-term", the contributor's own Linux
// front panel for this amplifier (AI-assisted). Its protocol was recovered
// by observing SPE's Windows program Term_15k_232.exe; SPE publishes no
// text for it here. None of SPE's code or font is included.
//
//   host -> amp: 55 55 55 01 <code> <code>
//   amp -> host: AA AA AA | len(le16) | ~len(le16) | 01 | leds |
//                data[len-2] | sum16(le)
//   data[0..319]   = 8 rows x 40 columns of glyph codes
//   data[320..359] = per-column inverse mask, bit n = row n
//
// =================================================================
// Modification history (NereusSDR):
//   2027-01-01 - Carried over from spe-term to C++/Qt by fecrec136,
//                AI-assisted via Anthropic Claude Code.
// =================================================================
#pragma once

#include <QByteArray>

#include <array>
#include <cstdint>

namespace NereusSDR::Spe {

inline constexpr int kColumns = 40;
inline constexpr int kRows = 8;
inline constexpr int kDataBytes = 360;
inline constexpr int kMaxLength = 4096;
inline constexpr int kReceiveCap = 8192;

// Command codes (spe-term proto.h).
enum class Key : uint8_t {
    Input = 0x01, BandDown, BandUp, Antenna, LDown, LUp, CDown, CUp,
    Tune, Off, Power, Display, Operate, Cat, Left, Right, Set,
    // Right-click combinations (spe-term main.c on_key_button).
    TuneWithOperate = 0x12, InputWithDisplay = 0x13, CUpWithDisplay = 0x15,
    LDownWithPower = 0x1C, LUpWithPower = 0x1D, CDownWithPower = 0x18, CUpWithPower = 0x19,
    LDownWithCat = 0x1E, LUpWithCat = 0x1F, CDownWithCat = 0x1A, CUpWithCat = 0x1B,
    RemoteOn = 0x80, RemoteOff = 0x81
};

// LED bits. A lamp is lit when all of its bits are 0 in the frame byte.
inline constexpr uint8_t kLedAlarm = 0x80;
inline constexpr uint8_t kLedTune = 0x40;
inline constexpr uint8_t kLedSet = 0x20;
inline constexpr uint8_t kLedOperate = 0x10;
inline constexpr uint8_t kLedTransmit = 0x18;
inline constexpr uint8_t kLedOn = 0x01;

struct Frame {
    uint8_t leds = 0xFF;
    std::array<uint8_t, kDataBytes> data{};

    bool ledOn(uint8_t mask) const { return (static_cast<uint8_t>(~leds) & mask) == mask; }
};

struct Cell {
    uint8_t glyph = 0;
    bool inverse = false;
};

inline Cell cellAt(const Frame& frame, int row, int column)
{
    uint8_t glyph = frame.data[row * kColumns + column];
    unsigned bit = frame.data[kRows * kColumns + column] & (1u << row);
    if (bit == 0x80u) {  // quirk of the bottom row, as in spe-term
        glyph = static_cast<uint8_t>(glyph + 0xE0);
        bit = 0;
    }
    return {glyph, bit != 0};
}

inline QByteArray command(Key key)
{
    QByteArray out("\x55\x55\x55\x01", 4);
    out.append(static_cast<char>(key));
    out.append(static_cast<char>(key));
    return out;
}

// Collects serial bytes and hands out whole, checksummed display frames.
class Parser {
public:
    void feed(const QByteArray& bytes)
    {
        m_buffer.append(bytes);
        if (m_buffer.size() > kReceiveCap) {
            m_buffer.remove(0, m_buffer.size() - kReceiveCap);
        }
    }

    void clear() { m_buffer.clear(); }

    bool next(Frame& frame)
    {
        while (m_buffer.size() >= 3) {
            if (!m_buffer.startsWith(QByteArray("\xAA\xAA\xAA", 3))) {
                m_buffer.remove(0, 1);
                continue;
            }
            if (m_buffer.size() < 8) {
                return false;
            }
            const int length = byteAt(3) | (byteAt(4) << 8);
            const int check = byteAt(5) | (byteAt(6) << 8);
            if ((length ^ check) != 0xFFFF || byteAt(7) != 1
                || length < 2 + kDataBytes || length > kMaxLength) {
                m_buffer.remove(0, 1);
                continue;
            }
            const int total = 7 + length + 2;
            if (m_buffer.size() < total) {
                return false;
            }
            unsigned sum = 0;
            for (int i = 7; i < 7 + length; ++i) {
                sum += static_cast<unsigned>(byteAt(i));
            }
            if ((sum & 0xFFFFu)
                != static_cast<unsigned>(byteAt(7 + length) | (byteAt(8 + length) << 8))) {
                m_buffer.remove(0, 1);
                continue;
            }
            frame.leds = static_cast<uint8_t>(byteAt(8));
            for (int i = 0; i < kDataBytes; ++i) {
                frame.data[i] = static_cast<uint8_t>(byteAt(9 + i));
            }
            m_buffer.remove(0, total);
            return true;
        }
        return false;
    }

private:
    int byteAt(int i) const { return static_cast<uint8_t>(m_buffer.at(i)); }

    QByteArray m_buffer;
};

} // namespace NereusSDR::Spe
