// no-port-check: NereusSDR-original. The host's CW key state (CWX, dot,
// dash and the HL2 CWX PTT) as one atomic that any thread may write and the
// protocol send threads read. The bit layouts are facts cited at p1Bits; no
// upstream logic is ported here.
// =================================================================
// src/core/CwKeyLine.h  (NereusSDR)
// =================================================================
//
// The key bits the host drives (R-CW-12, R-CW-15, R-CW-16). The CWX
// sender, the TCI key and the serial key reader write them; each
// RadioConnection owns one (RadioConnection::cwKeyLine()). Protocol 1
// reads p1Bits() on its EP2 sender thread for every frame; Protocol 2
// sends its high-priority packet on a change, posted by the change
// callback.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-24 - Transverters (VHF0-VHF13): MOX let go while the line runs late
//                (finish). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-24 - Transverters (VHF0-VHF13): a key pressed while transmit was
//                refused sends nothing until it is pressed again; Idle, where
//                MOX starts a key already down. J.J. Boyd (KG4VCF), AI-assisted
//                via Claude Code.
//   2026-10-26: CW transmit, the host key line (R-CW-12, R-CW-15,
//               R-CW-16). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-11-05: Hot keys plan Task 5 (R-HK-13): the soft dot and dash, a
//               second pair of bits. J.J. Boyd (KG4VCF), AI-assisted via
//               Anthropic Claude Code.
//   2026-12-23: Transverters (VHF0-VHF13): on one the radio's output pins
//               switch, the key waits for the pins and then goes out late by
//               one constant delay (Flow). J.J. Boyd (KG4VCF), AI-assisted
//               via Claude Code.
// =================================================================

#pragma once

#include <QtGlobal>

#include <atomic>
#include <chrono>
#include <deque>
#include <functional>
#include <mutex>
#include <optional>

#include "core/NereusCoreExport.h"

namespace NereusSDR {

class NEREUS_CORE_EXPORT CwKeyLine {
public:
    void setCwx(bool down);
    void setDot(bool down);
    void setDash(bool down);
    void setCwxPtt(bool on);
    // The hot keys' dot and dash (CwSoftPaddle). The serial reader and the soft
    // paddle never clear each other: dot(), dash() and p1Bits() report serial
    // OR soft.
    void setSoftDot(bool down);
    void setSoftDash(bool down);

    bool cwx() const;
    bool dot() const;
    bool dash() const;
    bool cwxPtt() const;

    // P1 order: dot<<2 | dash<<1 | cwx; HL2 adds cwxPtt<<3.
    // From Thetis networkproto1.c:738-741 [v2.10.3.15]; mi0bot networkproto1.c:1247-1258 [v2.10.3.13-beta2]
    quint8 p1Bits(bool hl2) const;

    // Called on the writer's thread after any change. Must not block.
    // Set once, before any writer starts; a setter that changes nothing
    // the readers can see does not call it.
    void setOnChange(std::function<void()> fn);

    // On a transverter that the radio's output pins switch, nothing may be
    // keyed until the pins have settled, and no element may be cut short for
    // it. The line then keeps each change with its time and lets them all out
    // later by the same amount, so the lengths and spacing are the sender's.
    //   Direct: the readers see the bits as they are. Every other band.
    //   Block:  transmit is refused. The readers see no key, and a change is
    //           forgotten. A key still down when the block ends, whatever
    //           follows it, reads up until it has been released and pressed
    //           again.
    //   Idle:   break-in is off and MOX is not on, which is no refusal. As
    //           Block, but a key still down when MOX comes on (holdForMox)
    //           starts there, unless it was already held off.
    //   Hold:   the readers see no key, and the changes wait.
    //   Pass:   the changes go out, all late by as much as the first waited.
    // The flow is set on the main thread; the writers and readers are the
    // same as before.
    enum class Flow : quint8 { Direct, Block, Idle, Hold, Pass };
    Flow flow() const { return m_flow.load(std::memory_order_acquire); }
    void direct();
    void block();
    void idle();
    void hold();
    // Hold with MOX on: from Idle, the keys already down wait for their turn.
    void holdForMox();
    void pass();
    // MOX was let go while passing. What waits still goes out, and the hold
    // that follows keeps only a key pressed after this.
    void finish();
    // Forgets what waits and what is down. A key still held reads up until
    // it has been released and pressed again. Nothing in Direct.
    void drop();
    // A key is down, or a change has not gone out yet. False in Direct, Block
    // and Idle.
    bool busy() const;
    using Clock = std::chrono::steady_clock;
    // When the last change went out, or will.
    Clock::time_point lastOut() const;
    // The last key was a paddle, so the radio's keyer makes the elements.
    bool lastWasPaddle() const;
    // The time until the next waiting change is due; none when none waits.
    // Protocol 2 sends on a change, so it asks when to send again.
    std::optional<std::chrono::nanoseconds> nextDue() const;
    // How long until everything that waits has gone out; zero in Hold.
    std::chrono::milliseconds waiting() const;
    // Called on the writer's thread after a change in Hold or Pass. Must not
    // block. Set once, before any writer starts.
    void setOnActivity(std::function<void()> fn);
    // Set before the line leaves Direct.
    void setClockForTest(std::function<Clock::time_point()> clock);

private:
    // The stored layout is the P1 one, so p1Bits is a mask.
    static constexpr quint8 kCwxBit    = 0x01;
    static constexpr quint8 kDashBit   = 0x02;
    static constexpr quint8 kDotBit    = 0x04;
    static constexpr quint8 kCwxPttBit = 0x08;   // HL2 only (MI0BOT)
    // From Thetis networkproto1.c:741 [v2.10.3.15] (& 0b00000111) and
    // mi0bot networkproto1.c:1252 [v2.10.3.13-beta2] (& 0b00001111).
    static constexpr quint8 kP1Mask    = 0x07;
    static constexpr quint8 kHl2Mask   = 0x0F;
    // NereusSDR-original, above the masks: the soft pair is each serial bit
    // shifted up, and reaches the readers only through keyBits().
    static constexpr int kSoftShift    = 4;
    static constexpr quint8 kSoftDashBit = kDashBit << kSoftShift;
    static constexpr quint8 kSoftDotBit  = kDotBit << kSoftShift;

    // What the readers see of the stored bits.
    static constexpr quint8 keyBits(quint8 stored)
    {
        return static_cast<quint8>((stored | (stored >> kSoftShift)) & kHl2Mask);
    }

    void setBit(quint8 bit, bool on);

    struct Change {
        Clock::time_point at;
        quint8 bits;
    };
    // What the readers see now, letting out what is due.
    quint8 outNow() const;
    Clock::time_point now() const;
    quint8 outLocked(Clock::time_point now) const;
    void holdFrom(bool startIdleKeys);
    void noteLocked(Clock::time_point now);
    void dropLocked();
    void holdOffDownLocked();

    std::atomic<quint8> m_bits{0};
    std::function<void()> m_onChange;   // set once before any writer starts
    std::function<void()> m_onActivity; // the same
    std::function<Clock::time_point()> m_clock;

    std::atomic<Flow> m_flow{Flow::Direct};
    // Stored bits that read up until released, in Direct too. Set under the
    // lock; a release clears its own bit without it. Always 0 on a line that
    // never left Direct.
    std::atomic<quint8> m_heldOff{0};
    // Guards what is below. Never taken in Direct.
    mutable std::mutex m_mutex;
    mutable std::deque<Change> m_waiting;
    mutable quint8 m_out{0};
    quint8 m_last{0};        // the last bits noted
    bool m_finishing{false}; // finish() came after the last pass()
    bool m_lastPaddle{false};
    Clock::duration m_delay{0};
    Clock::time_point m_lastAt{};
};

} // namespace NereusSDR
