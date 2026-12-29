#pragma once
// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
//   2026-12-25 - Created after a stalled main thread collected one posted
//                event per radio packet and never recovered. J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-25 - LatestValue, LevelBacklog for a key's level, and
//                FrameBacklog for display frames and rows. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-26 - LevelBacklog holds a press back while the program catches up
//                after a stop. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                Claude Code.
//   2026-12-26 - kOldPressLimit and waitedTooLong, one rule for every way to
//                key, and LevelBacklog says when a level is an old one.
//                J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.

#include "core/NereusCoreExport.h"
#include "core/ProgramStopWatch.h"

#include <QObject>
#include <QPointer>
#include <QTimer>

#include <algorithm>
#include <atomic>
#include <bit>
#include <chrono>
#include <cstddef>
#include <memory>
#include <optional>
#include <type_traits>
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

/// A bounded ring with a sequence number per cell: any thread may push or
/// pop, none takes a lock or waits.
template <typename T>
class BoundedRing final {
public:
    /// Holds at least `capacity` items (rounded up to a power of two).
    explicit BoundedRing(std::size_t capacity)
        : m_mask(std::bit_ceil(std::max<std::size_t>(capacity, 2)) - 1)
        , m_cells(std::make_unique<Cell[]>(m_mask + 1))
    {
        for (std::size_t i = 0; i <= m_mask; ++i) {
            m_cells[i].sequence.store(i, std::memory_order_relaxed);
        }
    }

    std::size_t capacity() const { return m_mask + 1; }

    /// False when full, or while a reader is inside the copy of the cell
    /// this item needs.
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

    /// Takes the oldest item; false when there is none.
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

private:
    struct Cell {
        std::atomic<std::size_t> sequence{0};
        T value{};
    };

    const std::size_t m_mask;
    std::unique_ptr<Cell[]> m_cells;
    std::atomic<std::size_t> m_writePosition{0};
    std::atomic<std::size_t> m_readPosition{0};
};

/// Whether an EventBacklog can hold the newest item apart from its ring.
template <typename T>
concept BacklogKeepsNewest = std::is_trivially_copyable_v<std::optional<T>>
    && std::atomic<std::optional<T>>::is_always_lock_free;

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
/// One thread pushes. push() takes no lock and does not wait for the reader:
/// it takes the oldest item out itself when the ring is full. Should the
/// reader be stopped in the middle of reading that very cell, the new item
/// has no room. One small enough to hold in an atomic (a flag, a number) is
/// then kept apart and read last, so the newest is never lost; a larger one
/// is dropped and counted.
///
/// Two others below: LatestValue hands over only the newest value, and
/// LevelBacklog the newest level of a key after a stall.
template <typename T, typename Weight = EventBacklogUnitWeight>
class EventBacklog final {
public:
    explicit EventBacklog(std::size_t capacity) : m_ring(capacity) {}

    std::size_t capacity() const { return m_ring.capacity(); }
    /// The total weight of the items dropped so far.
    quint64 dropped() const { return m_dropped.load(std::memory_order_relaxed); }
    const EventBacklogWake& wakeSource() const { return m_wake; }

    void push(const T& item)
    {
        if constexpr (BacklogKeepsNewest<T>) {
            // Older than this item, and not read yet: superseded.
            if (const std::optional<T> held = takeNewest()) { countDropped(*held); }
        }
        if (!m_ring.tryPush(item)) {
            T oldest{};
            if (m_ring.tryPop(oldest)) { countDropped(oldest); }
            if (!m_ring.tryPush(item)) {
                if constexpr (BacklogKeepsNewest<T>) {
                    m_newest.store(item, std::memory_order_release);
                } else {
                    countDropped(item);
                }
            }
        }
        if (!m_wakePending.exchange(true, std::memory_order_acq_rel)) {
            emit m_wake.wake();
        }
    }

    /// Discards what waits, uncounted.
    void clear()
    {
        T item{};
        for (std::size_t left = capacity(); left > 0 && m_ring.tryPop(item); --left) { }
        if constexpr (BacklogKeepsNewest<T>) { takeNewest(); }
    }

    /// On the reader's thread: hands every waiting item to `handler`, oldest
    /// first, until none waits or `context` is gone.
    template <typename Handler>
    void drain(const QPointer<QObject>& context, const Handler& handler)
    {
        beginRead();
        T item{};
        for (std::size_t left = capacity(); left > 0; --left) {
            if (!tryTake(item)) { return; }
            handler(item);
            if (!context) { return; }
        }
        // A full store read and possibly more: let the reader's thread do its
        // other work first.
        readAgain();
    }

    // The parts of a reading, for a reader with rules of its own.

    /// Before the reading, so an item pushed after it asks again.
    void beginRead() { m_wakePending.exchange(false, std::memory_order_acq_rel); }

    /// Takes the oldest item that waits; false when there is none.
    bool tryTake(T& item)
    {
        if (m_ring.tryPop(item)) { return true; }
        if constexpr (BacklogKeepsNewest<T>) {
            if (const std::optional<T> held = takeNewest()) {
                item = *held;
                return true;
            }
        }
        return false;
    }

    void readAgain()
    {
        if (!m_wakePending.exchange(true, std::memory_order_acq_rel)) {
            emit m_wake.wakeAgain();
        }
    }

private:
    struct NoNewest {};
    template <typename U>
    struct NewestCell { using type = NoNewest; };
    template <BacklogKeepsNewest U>
    struct NewestCell<U> { using type = std::atomic<std::optional<U>>; };

    std::optional<T> takeNewest() requires BacklogKeepsNewest<T>
    {
        return m_newest.exchange(std::nullopt, std::memory_order_acq_rel);
    }

    void countDropped(const T& item)
    {
        m_dropped.fetch_add(Weight{}(item), std::memory_order_relaxed);
    }

    BoundedRing<T> m_ring;
    typename NewestCell<T>::type m_newest{};
    std::atomic<bool> m_wakePending{false};
    std::atomic<quint64> m_dropped{0};
    EventBacklogWake m_wake;
};

/// Only the newest value waits, with at most one wake-up posted: for a
/// reading whose older values nobody needs. One thread pushes.
template <typename T>
class LatestValue final {
    static_assert(std::atomic<T>::is_always_lock_free);

public:
    const EventBacklogWake& wakeSource() const { return m_wake; }

    void push(T value)
    {
        m_value.store(value, std::memory_order_release);
        if (!m_wakePending.exchange(true, std::memory_order_acq_rel)) {
            emit m_wake.wake();
        }
    }

    template <typename Handler>
    void drain(const QPointer<QObject>&, const Handler& handler)
    {
        m_wakePending.exchange(false, std::memory_order_acq_rel);
        handler(m_value.load(std::memory_order_acquire));
    }

private:
    std::atomic<T> m_value{};
    std::atomic<bool> m_wakePending{false};
    EventBacklogWake m_wake;
};

/// How long a press may wait for a held reader and still count, whatever it
/// was made on (JJ's decisions, 2026-12-25 and 2026-12-26): the radio's PTT, a
/// serial line, VOX (LevelBacklog) or a hot key (HotKeyDispatcher). One that
/// waited longer keys only if it is still held. A release always counts.
inline constexpr std::chrono::milliseconds kOldPressLimit{250};

constexpr bool waitedTooLong(std::chrono::steady_clock::duration waited,
                             std::chrono::milliseconds limit = kOldPressLimit)
{
    return waited > limit;
}

/// The level of a key or PTT line. Levels that waited no longer than
/// `maxWait` are all handed over, in order, so a quick tap counts. Once one
/// has waited longer, the reader was held: only the newest level is handed
/// over, and the presses and releases before it are not replayed. A handler
/// that takes a second bool learns that from it, and from a third one that a
/// press was made and let go in there: it keys nothing, but may still end
/// something. The wait decides, not the number of levels, since a radio
/// repeats its level as often as once per ms.
/// One thread pushes, without a lock or a wait.
///
/// When the whole program was stopped, the pushing thread was too, and stamps
/// an old press with the time it went on. So while the program catches up
/// (ProgramStopWatch) an "on" is held back, and is handed over as an old one
/// if it is still the newest level afterwards. An "off" is never held back.
/// For that the store must be a shared one, as makeLevelBacklog makes it.
class LevelBacklog final : public std::enable_shared_from_this<LevelBacklog> {
public:
    /// Tells the time; a test may pass one it sets itself.
    using Clock = std::chrono::steady_clock::time_point (*)();

    LevelBacklog(std::size_t capacity, std::chrono::milliseconds maxWait,
                 Clock clock = &std::chrono::steady_clock::now)
        : m_store(capacity), m_maxWait(maxWait), m_clock(clock) {}

    const EventBacklogWake& wakeSource() const { return m_store.wakeSource(); }

    void push(bool on) { m_store.push((nowMs() << 1) | quint32(on)); }

    template <typename Handler>
    void drain(const QPointer<QObject>& context, const Handler& handler)
    {
        m_store.beginRead();
        quint32 level = 0;
        bool emptied = false;
        for (std::size_t left = m_store.capacity(); left > 0; --left) {
            if (!m_store.tryTake(level)) {
                emptied = true;
                break;
            }
            const bool old = waitedTooLong(std::chrono::milliseconds(waitedMs(level)), m_maxWait);
            bool on = (level & 1U) != 0;
            m_pressSkipped |= on && !m_lastOn;
            if (old) {
                // Those after it are newer: on to the last of them. Twice the
                // store, so levels still arriving cannot keep this going.
                for (std::size_t more = 2 * m_store.capacity();
                     more > 0 && m_store.tryTake(level); --more) {
                    on = (level & 1U) != 0;
                    m_pressSkipped |= on && !m_lastOn;
                }
            }
            m_heldBack = on && ProgramStopWatch::programCatchingUp();
            if (!m_heldBack) { handOver(handler, on, old); }
            if (!context) { return; }
            if (old) { break; }
        }
        if (!emptied) { m_store.readAgain(); }
        if (!m_heldBack) { return; }
        if (ProgramStopWatch::programCatchingUp()) {
            lookAgainLater(context);
        } else if (emptied) {
            m_heldBack = false;
            handOver(handler, true, true);
        }
    }

private:
    // 31 bits of milliseconds beside the level, so one level fits an atomic.
    // They wrap after 24 days; the difference does not mind.
    static constexpr quint32 kMsMask = 0x7FFFFFFFU;
    template <typename Handler>
    void handOver(const Handler& handler, bool on, bool old)
    {
        m_lastOn = on;
        const bool pressAlreadyOver = std::exchange(m_pressSkipped, false) && !on;
        if constexpr (std::is_invocable_v<const Handler&, bool, bool, bool>) {
            handler(on, old, pressAlreadyOver);
        } else if constexpr (std::is_invocable_v<const Handler&, bool, bool>) {
            handler(on, old);
        } else {
            handler(on);
        }
    }
    void lookAgainLater(QObject* context)
    {
        if (m_lookingAgain) { return; }
        m_lookingAgain = true;
        constexpr std::chrono::milliseconds kLookAgain{20};
        QTimer::singleShot(kLookAgain, context, [weak = weak_from_this()]() {
            if (const auto self = weak.lock()) {
                self->m_lookingAgain = false;
                self->m_store.readAgain();
            }
        });
    }
    quint32 nowMs() const
    {
        return quint32(std::chrono::duration_cast<std::chrono::milliseconds>(
            m_clock().time_since_epoch()).count()) & kMsMask;
    }
    quint32 waitedMs(quint32 level) const { return (nowMs() - (level >> 1)) & kMsMask; }

    EventBacklog<quint32> m_store;
    const std::chrono::milliseconds m_maxWait;
    const Clock m_clock;
    // The reader's thread only.
    bool m_heldBack{false};         // the newest level read is an "on" not handed over
    bool m_lookingAgain{false};
    bool m_lastOn{false};           // the last level handed over
    bool m_pressSkipped{false};     // an "on" read since then and not handed over
};

/// Display frames and waterfall ticks: one posted event per item, as a queued
/// signal has, so the items of several streams keep their places between each
/// other, but no more than a given number of them. At that number the oldest
/// item is dropped and counted, and the events already posted carry the rest.
/// One thread pushes, without a lock or a wait.
template <typename T>
class FrameBacklog final {
public:
    explicit FrameBacklog(std::size_t capacity) : m_ring(capacity + kMargin) {}

    quint64 dropped() const { return m_dropped.load(std::memory_order_relaxed); }
    const EventBacklogWake& wakeSource() const { return m_wake; }

    /// `limit`: how many may wait, for a frame rate that can change.
    void push(const T& item, std::size_t limit)
    {
        limit = std::clamp<std::size_t>(limit, 1, m_ring.capacity() - kMargin);
        if (!m_ring.tryPush(item)) {
            // Only while a reader is stopped inside that cell.
            m_dropped.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        std::size_t posted = m_posted.load(std::memory_order_acquire);
        while (posted < limit) {
            if (m_posted.compare_exchange_weak(posted, posted + 1, std::memory_order_acq_rel)) {
                emit m_wake.wake();
                return;
            }
        }
        T oldest{};
        if (m_ring.tryPop(oldest)) { m_dropped.fetch_add(1, std::memory_order_relaxed); }
    }

    /// On the reader's thread, for each event: hands over the oldest item.
    template <typename Handler>
    void drain(const QPointer<QObject>&, const Handler& handler)
    {
        m_posted.fetch_sub(1, std::memory_order_acq_rel);
        T item{};
        if (m_ring.tryPop(item)) { handler(item); }
    }

private:
    // The item being pushed and the one being read.
    static constexpr std::size_t kMargin = 2;

    BoundedRing<T> m_ring;
    std::atomic<std::size_t> m_posted{0};
    std::atomic<quint64> m_dropped{0};
    EventBacklogWake m_wake;
};

/// Connects a store to its reader: `handler` on `context`'s thread. With
/// Qt::AutoConnection a push from that same thread is handled at once, as a
/// plain connection would. Let the producer's Qt::DirectConnection lambda own
/// the store: what still waits goes with that connection. The reader stops
/// when `context` goes.
template <typename Store, typename Handler>
void connectBacklogReader(const std::shared_ptr<Store>& store, QObject* context,
                          Handler handler, Qt::ConnectionType type)
{
    const std::weak_ptr<Store> weak = store;
    const QPointer<QObject> guard(context);
    const auto read = [weak, guard, handler = std::move(handler)]() {
        if (const auto held = weak.lock()) { held->drain(guard, handler); }
    };
    QObject::connect(&store->wakeSource(), &EventBacklogWake::wake, context, read, type);
    QObject::connect(&store->wakeSource(), &EventBacklogWake::wakeAgain, context, read,
                     Qt::QueuedConnection);
}

template <typename T, typename Weight = EventBacklogUnitWeight, typename Handler>
std::shared_ptr<EventBacklog<T, Weight>> makeEventBacklog(
    QObject* context, std::size_t capacity, Handler handler,
    Qt::ConnectionType type = Qt::AutoConnection)
{
    auto store = std::make_shared<EventBacklog<T, Weight>>(capacity);
    connectBacklogReader(store, context, std::move(handler), type);
    return store;
}

template <typename Handler>
std::shared_ptr<LevelBacklog> makeLevelBacklog(QObject* context, std::size_t capacity,
                                               std::chrono::milliseconds maxWait, Handler handler,
                                               Qt::ConnectionType type = Qt::AutoConnection,
                                               LevelBacklog::Clock clock
                                                   = &std::chrono::steady_clock::now)
{
    auto store = std::make_shared<LevelBacklog>(capacity, maxWait, clock);
    connectBacklogReader(store, context, std::move(handler), type);
    return store;
}

template <typename T, typename Handler>
std::shared_ptr<LatestValue<T>> makeLatestValue(QObject* context, Handler handler,
                                                Qt::ConnectionType type = Qt::AutoConnection)
{
    auto store = std::make_shared<LatestValue<T>>();
    connectBacklogReader(store, context, std::move(handler), type);
    return store;
}

template <typename T, typename Handler>
std::shared_ptr<FrameBacklog<T>> makeFrameBacklog(QObject* context, std::size_t capacity,
                                                  Handler handler,
                                                  Qt::ConnectionType type = Qt::AutoConnection)
{
    auto store = std::make_shared<FrameBacklog<T>>(capacity);
    connectBacklogReader(store, context, std::move(handler), type);
    return store;
}

} // namespace NereusSDR
