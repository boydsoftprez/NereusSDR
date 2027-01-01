// no-port-check: NereusSDR-original. See CwKeyLine.h.
// =================================================================
// src/core/CwKeyLine.cpp  (NereusSDR)
// =================================================================
//
// Modification history (NereusSDR):
//   2026-12-24 - Transverters (VHF0-VHF13): MOX let go while the line runs late
//                (finish). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-24 - Transverters (VHF0-VHF13): a key pressed while transmit was
//                refused sends nothing until it is pressed again; Idle, where
//                MOX starts a key already down. J.J. Boyd (KG4VCF), AI-assisted
//                via Claude Code.
//   2026-12-23 - Transverters (VHF0-VHF13): a key that lands as the line
//                starts to hold is not lost. J.J. Boyd (KG4VCF), AI-assisted
//                via Claude Code.
//   2026-10-26: CW transmit, the host key line (R-CW-12, R-CW-15,
//               R-CW-16). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-11-05: Hot keys plan Task 5 (R-HK-13): the soft dot and dash. J.J.
//               Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-23: Transverters (VHF0-VHF13): Flow, the key that waits for the
//               output pins. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// =================================================================

#include "core/CwKeyLine.h"

#include <utility>

namespace NereusSDR {

void CwKeyLine::setCwx(bool down)   { setBit(kCwxBit, down); }
void CwKeyLine::setDot(bool down)   { setBit(kDotBit, down); }
void CwKeyLine::setDash(bool down)  { setBit(kDashBit, down); }
void CwKeyLine::setCwxPtt(bool on)  { setBit(kCwxPttBit, on); }
void CwKeyLine::setSoftDot(bool down)  { setBit(kSoftDotBit, down); }
void CwKeyLine::setSoftDash(bool down) { setBit(kSoftDashBit, down); }

bool CwKeyLine::cwx() const    { return (outNow() & kCwxBit) != 0; }
bool CwKeyLine::dot() const    { return (keyBits(outNow()) & kDotBit) != 0; }
bool CwKeyLine::dash() const   { return (keyBits(outNow()) & kDashBit) != 0; }
bool CwKeyLine::cwxPtt() const { return (outNow() & kCwxPttBit) != 0; }

quint8 CwKeyLine::p1Bits(bool hl2) const
{
    return static_cast<quint8>(keyBits(outNow()) & (hl2 ? kHl2Mask : kP1Mask));
}

void CwKeyLine::setOnChange(std::function<void()> fn)
{
    m_onChange = std::move(fn);
}

void CwKeyLine::setBit(quint8 bit, bool on)
{
    const quint8 others = static_cast<quint8>(~bit);
    const quint8 heldBefore = m_heldOff.load();
    // fetch_or / fetch_and change one bit without a read-modify-write
    // race, so two writers driving different bits never lose one.
    const quint8 before = on ? m_bits.fetch_or(bit) : m_bits.fetch_and(others);
    const quint8 after = on ? static_cast<quint8>(before | bit) : static_cast<quint8>(before & others);
    quint8 heldAfter = heldBefore;
    if (!on) {
        // Let go: the next press counts. After its bit, so no reader sees the
        // key down in between.
        m_heldOff.fetch_and(others);
        heldAfter = static_cast<quint8>(heldBefore & others);
    }
    // Serial dot down with soft dot going down too changes nothing on the
    // wire, unless the serial one is held off.
    const bool changed = keyBits(static_cast<quint8>(before & ~heldBefore))
        != keyBits(static_cast<quint8>(after & ~heldAfter));
    if (flow() != Flow::Direct) {
        if (before == after) {
            return;
        }
        {
            const std::lock_guard<std::mutex> lock(m_mutex);
            noteLocked(now());
        }
        const Flow seen = flow();
        if ((seen == Flow::Hold || seen == Flow::Pass) && m_onActivity) {
            m_onActivity();
        }
    }
    if (changed && m_onChange) {
        m_onChange();
    }
}

CwKeyLine::Clock::time_point CwKeyLine::now() const
{
    return m_clock ? m_clock() : Clock::now();
}

void CwKeyLine::setClockForTest(std::function<Clock::time_point()> clock)
{
    m_clock = std::move(clock);
}

void CwKeyLine::setOnActivity(std::function<void()> fn)
{
    m_onActivity = std::move(fn);
}

void CwKeyLine::noteLocked(Clock::time_point now)
{
    const Flow flow = m_flow.load(std::memory_order_relaxed);
    if (flow != Flow::Hold && flow != Flow::Pass) {
        return;
    }
    // Held off first, as in outNow: a release clears its key bit and then its
    // mark, without the lock. The other way round, a refused key let go in
    // between would look like a new one.
    const quint8 heldOff = m_heldOff.load();
    // The newest bits: another writer may have been here first.
    const quint8 bits = static_cast<quint8>(m_bits.load() & ~heldOff);
    if (bits == m_last) {
        return;
    }
    if (bits != 0) {
        m_lastPaddle = (keyBits(bits) & (kDotBit | kDashBit)) != 0;
    }
    m_last = bits;
    m_lastAt = now;
    m_waiting.push_back({now, bits});
}

void CwKeyLine::holdOffDownLocked()
{
    // Looked at again behind the store: a key let go in between has already
    // cleared its bit, and must not get it back.
    m_heldOff.store(m_bits.load());
    m_heldOff.fetch_and(m_bits.load());
}

void CwKeyLine::dropLocked()
{
    m_waiting.clear();
    holdOffDownLocked();
    m_last = 0;
    m_out = 0;
}

void CwKeyLine::direct()
{
    if (flow() == Flow::Direct) {
        return;
    }
    {
        const std::lock_guard<std::mutex> lock(m_mutex);
        // What was refused or stopped, and is still down, does not send here
        // either.
        const Flow before = m_flow.load(std::memory_order_relaxed);
        if (before == Flow::Block || before == Flow::Idle) {
            holdOffDownLocked();
        }
        m_waiting.clear();
        m_last = 0;
        m_out = 0;
        m_flow.store(Flow::Direct, std::memory_order_release);
    }
    if (m_onChange) {
        m_onChange();
    }
}

void CwKeyLine::block()
{
    if (flow() == Flow::Block) {
        return;
    }
    {
        const std::lock_guard<std::mutex> lock(m_mutex);
        m_flow.store(Flow::Block, std::memory_order_release);
        dropLocked();
    }
    if (m_onChange) {
        m_onChange();
    }
}

void CwKeyLine::idle()
{
    if (flow() == Flow::Idle) {
        return;
    }
    {
        const std::lock_guard<std::mutex> lock(m_mutex);
        const Flow before = m_flow.exchange(Flow::Idle, std::memory_order_acq_rel);
        if (before == Flow::Direct || before == Flow::Block) {
            // Down on another band, or while transmit was refused.
            holdOffDownLocked();
        }
        // After Hold or Pass MOX has ended: a key still down that was not held
        // off starts again with the next MOX, as on every other band.
        m_waiting.clear();
        m_last = 0;
        m_out = 0;
    }
    if (m_onChange) {
        m_onChange();
    }
}

void CwKeyLine::hold()       { holdFrom(false); }
void CwKeyLine::holdForMox() { holdFrom(true); }

void CwKeyLine::holdFrom(bool startIdleKeys)
{
    if (flow() == Flow::Hold) {
        return;
    }
    bool pressed = false;
    {
        const std::lock_guard<std::mutex> lock(m_mutex);
        const Clock::time_point at = now();
        const Flow before = m_flow.exchange(Flow::Hold, std::memory_order_acq_rel);
        // While passing, every key the line has seen is in one of these. One
        // that is in neither landed just now, its writer waiting for the
        // lock: it is new, and is held for its turn.
        // After finish() what it held off is all that is not new.
        const quint8 seen = static_cast<quint8>((m_finishing ? 0 : m_last) | m_heldOff.load());
        // After Block that is every key down: pressed while transmit was
        // refused, it waits for a new press and not for its turn.
        // After Idle it is too, unless MOX is what ended it.
        if (before != Flow::Idle || !startIdleKeys) {
            dropLocked();
        }
        if (before == Flow::Pass) {
            m_heldOff.fetch_and(seen);
        }
        noteLocked(at);
        pressed = !m_waiting.empty();
    }
    if (m_onChange) {
        m_onChange();
    }
    if (pressed && m_onActivity) {
        m_onActivity();
    }
}

void CwKeyLine::pass()
{
    if (flow() == Flow::Pass) {
        return;
    }
    {
        const std::lock_guard<std::mutex> lock(m_mutex);
        const Clock::time_point at = now();
        const Flow before = m_flow.exchange(Flow::Pass, std::memory_order_acq_rel);
        if (before == Flow::Block || before == Flow::Idle) {
            dropLocked();
        } else if (before != Flow::Hold) {
            noteLocked(at);
        }
        m_finishing = false;
        m_delay = m_waiting.empty() ? Clock::duration{0} : at - m_waiting.front().at;
    }
    if (m_onChange) {
        m_onChange();
    }
}

void CwKeyLine::finish()
{
    const std::lock_guard<std::mutex> lock(m_mutex);
    if (m_flow.load(std::memory_order_relaxed) == Flow::Pass) {
        holdOffDownLocked();
        m_finishing = true;
    }
}

void CwKeyLine::drop()
{
    if (flow() == Flow::Direct) {
        return;
    }
    {
        const std::lock_guard<std::mutex> lock(m_mutex);
        dropLocked();
    }
    if (m_onChange) {
        m_onChange();
    }
}

quint8 CwKeyLine::outLocked(Clock::time_point now) const
{
    if (m_flow.load(std::memory_order_relaxed) != Flow::Pass) {
        return 0;
    }
    while (!m_waiting.empty() && m_waiting.front().at + m_delay <= now) {
        m_out = m_waiting.front().bits;
        m_waiting.pop_front();
    }
    return m_out;
}

quint8 CwKeyLine::outNow() const
{
    if (flow() == Flow::Direct) {
        // Held off first: a release clears its key bit ahead of this one.
        const quint8 heldOff = m_heldOff.load();
        return static_cast<quint8>(m_bits.load() & ~heldOff);
    }
    const std::lock_guard<std::mutex> lock(m_mutex);
    return outLocked(now());
}

bool CwKeyLine::busy() const
{
    if (flow() == Flow::Direct) {
        return false;
    }
    const std::lock_guard<std::mutex> lock(m_mutex);
    return outLocked(now()) != 0 || !m_waiting.empty() || m_last != 0;
}

CwKeyLine::Clock::time_point CwKeyLine::lastOut() const
{
    const std::lock_guard<std::mutex> lock(m_mutex);
    return m_lastAt + m_delay;
}

bool CwKeyLine::lastWasPaddle() const
{
    const std::lock_guard<std::mutex> lock(m_mutex);
    return m_lastPaddle;
}

std::optional<std::chrono::nanoseconds> CwKeyLine::nextDue() const
{
    if (flow() != Flow::Pass) {
        return std::nullopt;
    }
    const std::lock_guard<std::mutex> lock(m_mutex);
    const Clock::time_point at = now();
    outLocked(at);
    if (m_waiting.empty()) {
        return std::nullopt;
    }
    return std::chrono::duration_cast<std::chrono::nanoseconds>(m_waiting.front().at + m_delay - at);
}

std::chrono::milliseconds CwKeyLine::waiting() const
{
    if (flow() != Flow::Pass) {
        return std::chrono::milliseconds{0};
    }
    const std::lock_guard<std::mutex> lock(m_mutex);
    const Clock::time_point at = now();
    outLocked(at);
    if (m_waiting.empty()) {
        return std::chrono::milliseconds{0};
    }
    return std::chrono::ceil<std::chrono::milliseconds>(m_waiting.back().at + m_delay - at);
}

} // namespace NereusSDR
