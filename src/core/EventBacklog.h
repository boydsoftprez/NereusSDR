#pragma once
// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
//   2026-12-25 - Created after a stalled main thread collected one posted
//                event per radio packet and never recovered. J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code.

#include "core/NereusCoreExport.h"

#include <QObject>
#include <QPointer>

#include <algorithm>
#include <atomic>
#include <bit>
#include <cstddef>
#include <memory>
#include <utility>

namespace NereusSDR {

/// The signals an EventBacklog wakes its reader with.
class NEREUS_CORE_EXPORT EventBacklogWake final : public QObject {
    Q_OBJECT

public:
    EventBacklogWake();
    ~EventBacklogWake() override;

signals:
    void wake();
    /// From the reader itself, with more to read: always queued.
    void wakeAgain();
};

/// What one dropped item counts for: itself.
struct EventBacklogUnitWeight {
    template <typename T>
    quint64 operator()(const T&) const { return 1; }
};

/// Hands items from a fast thread (the connection thread, once per radio
/// packet) to a slower one (the main thread) without filling the slower
/// thread's event list. Items wait in a store of fixed size and at most one
/// wake-up is posted at a time, however long the reader is held. When the
/// store is full the oldest item is dropped and counted.
///
/// A queued signal per packet has no such limit: Qt 6.11 on Windows walks a
/// thread's whole posted-event list, with its lock held, for each tick of a
/// fast timer, so a long enough list never empties again.
///
/// push() takes no lock and does not wait for the reader. It is a bounded
/// ring with a sequence number per cell, so a writer that finds the ring full
/// takes the oldest item out itself. Any thread may push.
template <typename T, typename Weight = EventBacklogUnitWeight>
class EventBacklog final {
public:
    /// Holds at least `capacity` items (rounded up to a power of two).
    explicit EventBacklog(std::size_t capacity)
        : m_mask(std::bit_ceil(std::max<std::size_t>(capacity, 2)) - 1)
        , m_cells(std::make_unique<Cell[]>(m_mask + 1))
    {
        for (std::size_t i = 0; i <= m_mask; ++i) {
            m_cells[i].sequence.store(i, std::memory_order_relaxed);
        }
    }

    std::size_t capacity() const { return m_mask + 1; }
    /// The total weight of the items dropped so far.
    quint64 dropped() const { return m_dropped.load(std::memory_order_relaxed); }
    const EventBacklogWake& wakeSource() const { return m_wake; }

    void push(const T& item)
    {
        if (!tryPush(item)) {
            T oldest{};
            if (tryPop(oldest)) { countDropped(oldest); }
            // Still full only while the reader is inside the copy of the
            // cell this item needs. Never wait for it.
            if (!tryPush(item)) { countDropped(item); }
        }
        requestWake();
    }

    /// Discards what waits, uncounted.
    void clear()
    {
        T item{};
        for (std::size_t left = capacity(); left > 0 && tryPop(item); --left) { }
    }

    /// On the reader's thread: hands every waiting item to `handler`, oldest
    /// first, until none waits or `context` is gone.
    template <typename Handler>
    void drain(const QPointer<QObject>& context, const Handler& handler)
    {
        // Before the reading, so an item pushed after it asks again.
        m_wakePending.exchange(false, std::memory_order_acq_rel);
        T item{};
        for (std::size_t left = capacity(); left > 0; --left) {
            if (!tryPop(item)) { return; }
            handler(item);
            if (!context) { return; }
        }
        // A full store read and possibly more: let the reader's thread do its
        // other work first.
        if (!m_wakePending.exchange(true, std::memory_order_acq_rel)) {
            emit m_wake.wakeAgain();
        }
    }

private:
    struct Cell {
        std::atomic<std::size_t> sequence{0};
        T value{};
    };

    void requestWake()
    {
        if (!m_wakePending.exchange(true, std::memory_order_acq_rel)) {
            emit m_wake.wake();
        }
    }

    void countDropped(const T& item)
    {
        m_dropped.fetch_add(Weight{}(item), std::memory_order_relaxed);
    }

    bool tryPush(const T& item)
    {
        std::size_t position = m_writePosition.load(std::memory_order_relaxed);
        for (;;) {
            Cell& cell = m_cells[position & m_mask];
            const auto difference = static_cast<std::ptrdiff_t>(
                cell.sequence.load(std::memory_order_acquire) - position);
            if (difference < 0) { return false; }
            if (difference > 0) {
                position = m_writePosition.load(std::memory_order_relaxed);
            } else if (m_writePosition.compare_exchange_weak(position, position + 1,
                                                             std::memory_order_relaxed)) {
                cell.value = item;
                cell.sequence.store(position + 1, std::memory_order_release);
                return true;
            }
        }
    }

    bool tryPop(T& item)
    {
        std::size_t position = m_readPosition.load(std::memory_order_relaxed);
        for (;;) {
            Cell& cell = m_cells[position & m_mask];
            const auto difference = static_cast<std::ptrdiff_t>(
                cell.sequence.load(std::memory_order_acquire) - (position + 1));
            if (difference < 0) { return false; }
            if (difference > 0) {
                position = m_readPosition.load(std::memory_order_relaxed);
            } else if (m_readPosition.compare_exchange_weak(position, position + 1,
                                                            std::memory_order_relaxed)) {
                item = std::exchange(cell.value, T{});
                cell.sequence.store(position + m_mask + 1, std::memory_order_release);
                return true;
            }
        }
    }

    const std::size_t m_mask;
    std::unique_ptr<Cell[]> m_cells;
    std::atomic<std::size_t> m_writePosition{0};
    std::atomic<std::size_t> m_readPosition{0};
    std::atomic<bool> m_wakePending{false};
    std::atomic<quint64> m_dropped{0};
    EventBacklogWake m_wake;
};

/// A backlog read by `handler` on `context`'s thread. With the default type a
/// push from that same thread is handled at once, as a plain connection would.
/// Let the producer's Qt::DirectConnection lambda own the result: what still
/// waits goes with that connection. The reader stops when `context` goes.
template <typename T, typename Weight = EventBacklogUnitWeight, typename Handler>
std::shared_ptr<EventBacklog<T, Weight>> makeEventBacklog(
    QObject* context, std::size_t capacity, Handler handler,
    Qt::ConnectionType type = Qt::AutoConnection)
{
    auto backlog = std::make_shared<EventBacklog<T, Weight>>(capacity);
    const std::weak_ptr<EventBacklog<T, Weight>> weak = backlog;
    const QPointer<QObject> guard(context);
    const auto read = [weak, guard, handler = std::move(handler)]() {
        if (const auto held = weak.lock()) { held->drain(guard, handler); }
    };
    QObject::connect(&backlog->wakeSource(), &EventBacklogWake::wake, context, read, type);
    QObject::connect(&backlog->wakeSource(), &EventBacklogWake::wakeAgain, context, read,
                     Qt::QueuedConnection);
    return backlog;
}

} // namespace NereusSDR
