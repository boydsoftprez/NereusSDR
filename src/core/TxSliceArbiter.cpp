// =================================================================
// src/core/TxSliceArbiter.cpp  (NereusSDR)
// =================================================================
//
// NereusSDR-original; no upstream port. See TxSliceArbiter.h for header
// notes and design reference.
//
// Modification history (NereusSDR):
//   2026-12-27 The transmit slice closed under a key: the next is bound once
//   2026-12-22 The transmit slice closed under a key: the next is bound once
//              the radio is in receive, as a handoff is (syncToSliceList).
//              J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-10-14 Preserve saved TX intent until roster restoration completes.
//              J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-09-25 iPhone app plan Task 34 (R-IOS-03): the handoff while keyed
//              waits for the unkey gate. J.J. Boyd (KG4VCF), AI-assisted via
//              Anthropic Claude Code.
//   2026-09-26  J.J. Boyd / KG4VCF  iPhone app plan Task 77 (R-IOS-02,
//                                    R-IOS-03, R-IOS-13): owner lookup,
//                                    requestHandoff for a requester,
//                                    bindForHolder, the first bind among the
//                                    holder's slices, the freeze. AI-assisted
//                                    via Anthropic Claude Code.
//   2026-09-28  J.J. Boyd / KG4VCF  Slice control plan Task 2: the owner
//                                    lookup is a transmit access check, so
//                                    a listened slice is never bound for
//                                    its listener. AI-assisted via
//                                    Anthropic Claude Code.
//   2026-09-28  J.J. Boyd / KG4VCF  Slice control fix wave (Critical 1): a
//                                    move waiting for the unkey gate is
//                                    checked again before the flag lands,
//                                    and pendingHandoffChanged announces
//                                    the waiting target. AI-assisted via
//                                    Anthropic Claude Code.
//   2026-09-29  J.J. Boyd / KG4VCF  Slice control fix wave, round 2: a
//                                    dropped waiting move says whether
//                                    transmit or the slice changed hands.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-29  J.J. Boyd / KG4VCF  Slice control plan Task 7:
//                                    releaseBinding for a Core left with no
//                                    slice. AI-assisted via Anthropic
//                                    Claude Code.
//   2026-09-29  J.J. Boyd / KG4VCF  Slice control fix wave (whole-branch
//                                    review, Critical 1): releaseBinding
//                                    unkeys through the unkey gate before
//                                    the binding ends. AI-assisted via
//                                    Anthropic Claude Code.
// =================================================================
#include "core/TxSliceArbiter.h"
#include <QPointer>
#include <algorithm>
#include "models/SliceModel.h"
#include "core/MoxController.h"
#include "core/AppSettings.h"
#include "core/safety/UnkeyGate.h"

namespace NereusSDR {
namespace {
QList<QPointer<SliceModel>> arbiterSliceSnapshot(const QVector<SliceModel*>& slices)
{
    QList<QPointer<SliceModel>> result;
    for (SliceModel* slice : slices) { result.append(slice); }
    return result;
}
}


TxSliceArbiter::TxSliceArbiter(QObject* parent) : QObject(parent) {}

void TxSliceArbiter::setMoxController(MoxController* mox) { m_mox = mox; }

// Pure wiring: deliberately does NOT sync. An initial bind carries an RF
// guard that needs the MoxController, so binding as a side effect of
// whichever setter happened to be called first would make RF safety depend
// on wiring order. Callers hand over the list, finish wiring, then call
// syncToSliceList() (RadioModel does it from addSlice / removeSlice).
void TxSliceArbiter::setSliceList(QVector<SliceModel*>* slices) { m_slices = slices; }

void TxSliceArbiter::setTransmitAccess(TransmitAccess mayTransmit, ActiveLookup active)
{
    m_mayTransmit = std::move(mayTransmit);
    m_active = std::move(active);
}

bool TxSliceArbiter::requestHandoff(int sliceId, const QByteArray& requester)
{
    const QPointer<TxSliceArbiter> self(this);
    // iPhone app plan Task 77 (ruling 8.10): the holder's verb, for its own
    // slices. A slice another owner has, or one the requester only listens
    // to (slice control plan Task 2), is refused before anything moves.
    const TransmitAccess mayTransmit = m_mayTransmit;
    const bool allowed = !mayTransmit || mayTransmit(requester, sliceId);
    if (!self) { return false; }
    if (!allowed) {
        emit handoffBlocked(sliceId, QStringLiteral("That slice is another device's."));
        return false;
    }
    return requestHandoffFrom(sliceId, requester);
}

bool TxSliceArbiter::pendingMayLand(int sliceId, const QByteArray& requester) const
{
    const QPointer<const TxSliceArbiter> self(this);
    const TransmitAccess mayTransmit = m_mayTransmit;
    const HolderLookup lookupHolder = m_holder;
    // Slice control fix wave (Critical 1): control of the slice may have
    // passed while the move waited for the unkey. The flag lands only on a
    // slice the holder, and the device that asked, may still transmit on.
    if (!mayTransmit) {
        return true;
    }
    const QByteArray holder = lookupHolder ? lookupHolder() : QByteArray();
    if (!self) { return false; }
    if (!holder.isEmpty() && !mayTransmit(holder, sliceId)) {
        return false;
    }
    if (!self) { return false; }
    const bool allowed = requester.isEmpty() || mayTransmit(requester, sliceId);
    return self && allowed;
}

bool TxSliceArbiter::bindForHolder(const QByteArray& holder, int preferredSliceId)
{
    if (m_remote || !m_slices || holder.isEmpty() || !m_mayTransmit || isFrozen()) {
        return false;
    }
    int target = -1;
    if (preferredSliceId >= 0 && sliceWithId(preferredSliceId) != nullptr
        && m_mayTransmit(holder, preferredSliceId)) {
        target = preferredSliceId;
    } else if (m_active) {
        const int active = m_active(holder);
        if (active >= 0 && sliceWithId(active) != nullptr && m_mayTransmit(holder, active)) {
            target = active;
        }
    }
    if (target < 0) {
        return false;
    }
    return requestHandoff(target);
}

SliceModel* TxSliceArbiter::txBoundSlice() const
{
    if (!m_slices) { return nullptr; }
    for (SliceModel* slice : *m_slices) {
        if (slice && slice->sliceIndex() == m_txBoundSliceId) {
            return slice;
        }
    }
    return nullptr;
}

// ---------------------------------------------------------------------------
// syncToSliceList: the initial binding, and the invariant's repair arm.
//
// The defect this closes: requestHandoff was the ONLY writer of
// SliceModel::txSlice, and it early-returns when the requested index already
// equals m_txBoundSliceId. A default binding therefore has to be established
// took that arm and never raised the flag. A single-slice session, and any
// session where the operator never explicitly moved TX, therefore ran with
// isTxSlice() false on every slice for the life of the process, silently
// disabling every consumer that asks which slice transmits.
//
// The flag on the SliceModel is the authority for WHICH slice transmits;
// m_txBoundSliceId is a cache of that slice's stable identity. Deriving the
// ID from the flag (rather than the other way round) is what makes
// this safe to call after a removal: the flagged OBJECT survives the list
// mutation, only its position moves.
// ---------------------------------------------------------------------------
void TxSliceArbiter::syncToSliceList()
{
    const QPointer<TxSliceArbiter> self(this);
    // Remote-daemon R2 Task 5: on a remote client which slice transmits
    // is the daemon's decision, mirrored in by a later task, so this
    // whole method -- the initial-bind arm's setTxSlice(true) at the
    // bottom, and the defensive-normalisation arm's setTxSlice(false)
    // calls -- is a no-op. Gated at the top rather than around each
    // individual write so m_txBoundSliceId and the flags it names stay in
    // agreement (txBoundSlice()'s documented invariant); guarding only
    // the writes and letting the ID bookkeeping run regardless would
    // leave m_txBoundSliceId naming a slice whose isTxSlice() reads
    // false. See design addendum docs/architecture/
    // 2026-08-03-remote-daemon-r2-r3-design-addendum.md section 4.1.
    if (m_remote) { return; }

    if (!m_slices || m_slices->isEmpty()) {
        // No slices, so no binding to hold. Pending restore intent stays
        // separate from the live cache until roster admission completes.
        return;
    }

    QPointer<SliceModel> firstFlagged;
    int flaggedCount = 0;
    for (SliceModel* s : *m_slices) {
        if (s && s->isTxSlice()) {
            if (!firstFlagged) { firstFlagged = s; }
            ++flaggedCount;
        }
    }

    if (flaggedCount == 1) {
        // The transmitter is where it was; silently adopt its stable ID.
        // Deliberately silent: txBoundSliceChanged means "the transmitter
        // moved to a different slice", and subscribers act on it (re-badge
        // every VFO flag, re-push the transmit frequency, toast the
        // operator). Announcing a re-index would tell them a handoff
        // happened that did not.
        m_txBoundSliceId = firstFlagged->sliceIndex();
        return;
    }

    if (flaggedCount > 1) {
        // Defensive: nothing outside this class writes the flag today, so
        // this is a guard against a future second writer rather than a live
        // path. Keep the slice the stable ID already names if it is flagged,
        // otherwise the first flagged slice, and clear the rest.
        QPointer<SliceModel> keep(txBoundSlice());
        if (!keep || !keep->isTxSlice()) {
            keep = firstFlagged;
        }
        for (const QPointer<SliceModel>& slice : arbiterSliceSnapshot(*m_slices)) {
            if (slice && sliceWithId(slice->sliceIndex()) == slice.data() && slice != keep) {
                slice->setTxSlice(false);
                if (!self) { return; }
            }
        }
        if (!keep || sliceWithId(keep->sliceIndex()) != keep.data() || !keep->isTxSlice()) { return; }
        m_txBoundSliceId = keep->sliceIndex();
        return;
    }

    if (m_bindPending) { return; }   // bound at the unkey, below

    // The transmit slice was closed under a key, or while one is being
    // released: the next slice's relay, drive and frequency would go out on
    // the air. Bound once the radio is in receive (or the gate stopped
    // transmit at once). A handoff asked for first settles first: the flag it
    // placed is adopted then, and one it was refused is bound here.
    const bool keyed = m_mox && (m_mox->isMox() || m_mox->state() != MoxState::Rx);
    if (keyed && m_unkeyGate) {
        m_bindPending = true;
        m_unkeyGate->unkey(QStringLiteral("The transmit slice closed."), this,
                           [this, self](UnkeyOutcome) {
            if (!self || !m_bindPending) { return; }
            m_bindPending = false;
            const bool flagged = m_slices
                && std::any_of(m_slices->cbegin(), m_slices->cend(),
                               [](const SliceModel* s) { return s && s->isTxSlice(); });
            if (m_slices && !m_slices->isEmpty() && !flagged) { bindFirst(); }
        });
        return;
    }
    bindFirst();
}

void TxSliceArbiter::bindFirst()
{
    const QPointer<TxSliceArbiter> self(this);
    // ── Initial bind ────────────────────────────────────────────────────
    // Nothing is flagged and slices exist, so the transmitter has no home.
    // Give it one. Honour the current ID (which load() may have restored
    // from AppSettings) when it names a live slice; otherwise fall back to
    // slice A, per design §6 "Restore on launch": "If that slice doesn't
    // exist post-restore (e.g. operator deleted it last session), default to
    // Slice A."
    QPointer<SliceModel> slice(txBoundSlice());
    // iPhone app plan Task 77 (ruling 8.13): with a holder that owns
    // slices, the first bind is among them: the restored id when it is
    // one of them, otherwise the holder's active slice.
    const HolderLookup lookupHolder = m_holder;
    const TransmitAccess mayTransmit = m_mayTransmit;
    const ActiveLookup lookupActive = m_active;
    const QByteArray holder = lookupHolder ? lookupHolder() : QByteArray();
    if (!self) { return; }
    if (!holder.isEmpty() && mayTransmit) {
        if (slice == nullptr || !mayTransmit(holder, slice->sliceIndex())) {
            if (!self) { return; }
            const int active = lookupActive ? lookupActive(holder) : -1;
            if (!self) { return; }
            const QPointer<SliceModel> own(sliceWithId(active));
            const bool allowed = own && mayTransmit(holder, active);
            if (!self) { return; }
            if (allowed && own && sliceWithId(active) == own.data()) { slice = own; }
        }
    }
    if (!self) { return; }
    if (!slice) {
        for (SliceModel* candidate : *m_slices) {
            if (candidate) {
                slice = candidate;
                break;
            }
        }
    }
    if (!self || !slice || sliceWithId(slice->sliceIndex()) != slice.data()) { return; }

    // RF-safe without an unkey gate, same guard requestHandoff uses.
    // Unreachable on the true first bind (nothing to key from before a slice
    // exists); present for the degenerate keyed-but-unbound case.
    if (m_mox && m_mox->isMox()) {
        m_mox->setMox(false);
        if (!self) { return; }
    }

    if (!slice || sliceWithId(slice->sliceIndex()) != slice.data()) { return; }
    slice->setTxSlice(true);
    if (!self) { return; }
    if (!slice || sliceWithId(slice->sliceIndex()) != slice.data() || !slice->isTxSlice()) { return; }
    m_txBoundSliceId = slice->sliceIndex();
    // oldId -1: there was no previous binding, so this is not a handoff.
    // Subscribers that treat it as one (status-bar "TX > Slice X" toast)
    // check for the sentinel.
    emit txBoundSliceChanged(-1, m_txBoundSliceId);
}

bool TxSliceArbiter::requestHandoff(int sliceId)
{
    return requestHandoffFrom(sliceId, QByteArray());
}

bool TxSliceArbiter::requestHandoffFrom(int sliceId, const QByteArray& requester)
{
    const QPointer<TxSliceArbiter> self(this);
    // Remote-daemon R2 Task 5: same reasoning as syncToSliceList() above.
    // A local operator TX-slice click funnels through here; on a remote
    // client that click is a later task's job to forward to the daemon
    // as a command instead, not something to resolve locally against a
    // slice list the daemon does not know this process changed.
    //
    // Deliberately does not emit handoffBlocked, unlike every other
    // `return false` path below (e.g. "Slice ID not found") -- this is
    // not a rejected request, it is a request this class does not yet
    // have anywhere to route. Emitting the existing signal would read as
    // "your target slice was invalid," which is not true here and would
    // misdirect whatever UI reacts to it.
    if (m_remote) { return false; }

    QPointer<SliceModel> target;
    if (m_slices) {
        for (SliceModel* slice : *m_slices) {
            if (slice && slice->sliceIndex() == sliceId) {
                target = slice;
                break;
            }
        }
    }
    if (!target) {
        emit handoffBlocked(sliceId, QStringLiteral("Slice ID not found"));
        return false;
    }

    // iPhone app plan Task 77 (ruling 8.11): the flag never moves while
    // the station device is keyed; the freeze ends with the press.
    const bool frozen = !target->isTxSlice() && isFrozen();
    if (!self || !target || sliceWithId(sliceId) != target.data()) { return false; }
    if (frozen) {
        emit handoffBlocked(sliceId, QStringLiteral("The radio is on the air."));
        return false;
    }

    // An accepted live choice supersedes startup intent, including an A no-op.
    cancelRestore();
    if (target->isTxSlice()) {
        m_txBoundSliceId = sliceId;
        setPending(-1, QByteArray());   // a waiting move to elsewhere is dropped
        return self;  // already TX-bound, no-op
    }

    // RF-safe handoff: drop MOX before changing TX-bound slice.
    //
    // iPhone app plan Task 34 (R-IOS-03; remote design section 12.2): with
    // the unkey gate the flag moves only once MOX reached receive (or the
    // gate timed out and stopped transmit at once), for a local handoff as
    // for a remote one. Moving it on the next statement put the new slice's
    // transmit frequency on the wire before MOX off, so the down-slew tail
    // could go out on the new frequency (Task 33's report, concern 2).
    const bool keyed = m_mox && (m_mox->isMox() || m_mox->state() != MoxState::Rx);
    if (keyed && m_unkeyGate) {
        const bool alreadyWaiting = m_pendingHandoffId >= 0;
        setPending(sliceId, requester);
        if (!self) { return false; }
        if (!alreadyWaiting) {
            m_unkeyGate->unkey(QStringLiteral("The transmit slice moved."), this,
                               [this, self](UnkeyOutcome) {
                if (!self) { return; }
                const int pending = m_pendingHandoffId;
                const QByteArray requester = m_pendingRequester;
                const QByteArray askedHolder = m_pendingHolder;
                setPending(-1, QByteArray());
                if (!self) { return; }
                const QPointer<SliceModel> next(sliceWithId(pending));
                if (!next || next->isTxSlice()) {
                    return;
                }
                // Slice control fix wave (Critical 1): checked again now,
                // so a slice another device took while the key ended never
                // carries this holder's transmit.
                const bool mayLand = pendingMayLand(pending, requester);
                if (!self || !next || sliceWithId(pending) != next.data()) { return; }
                if (!mayLand) {
                    // Fix wave, round 2: say what changed hands.
                    const HolderLookup lookupHolder = m_holder;
                    const QByteArray holderNow = lookupHolder ? lookupHolder() : QByteArray();
                    if (!self) { return; }
                    const bool transmitPassed = holderNow != askedHolder;
                    emit handoffBlocked(
                        pending, transmitPassed
                            ? QStringLiteral("Transmit passed to another device, so the "
                                             "transmit slice did not move.")
                            : QStringLiteral("Another device controls that slice now, "
                                             "so the transmit slice did not move."));
                    return;
                }
                flipTo(next);
            });
        }
        return true;
    }
    if (m_mox && m_mox->isMox()) {
        m_mox->setMox(false);
        if (!self) { return false; }
        // Without a gate the flag moves now; MOX is already off in the
        // controller, the hardware at the end of the TX-to-RX walk.
    }
    if (!target || sliceWithId(sliceId) != target.data()) { return false; }
    flipTo(target);
    return true;
}

void TxSliceArbiter::releaseBinding()
{
    const QPointer<TxSliceArbiter> self(this);
    if (m_remote) {
        return;
    }
    cancelRestore();
    setPending(-1, QByteArray());
    if (!self) { return; }
    const int old = m_txBoundSliceId;
    if (old < 0) {
        return;
    }
    // Slice control fix wave (whole-branch review, Critical 1): the
    // binding never ends under a key. Keyed, the radio unkeys through the
    // gate first, as a handoff does, and the binding ends once it is in
    // receive (or the gate stopped transmit at once).
    const bool keyed = m_mox && (m_mox->isMox() || m_mox->state() != MoxState::Rx);
    if (keyed && m_unkeyGate) {
        m_unkeyGate->unkey(QStringLiteral("The transmit slice closed."), this,
                           [this, self, old](UnkeyOutcome) {
            if (!self) { return; }
            // A new binding or a slice on the same id meanwhile: nothing
            // to end.
            if (m_txBoundSliceId != old || sliceWithId(old) != nullptr) {
                return;
            }
            m_txBoundSliceId = -1;
            emit txBoundSliceChanged(old, -1);
        });
        return;
    }
    if (m_mox && m_mox->isMox()) {
        m_mox->setMox(false);
        if (!self) { return; }
    }
    m_txBoundSliceId = -1;
    emit txBoundSliceChanged(old, -1);
}

void TxSliceArbiter::setPending(int sliceId, const QByteArray& requester)
{
    const QPointer<TxSliceArbiter> self(this);
    m_pendingRequester = requester;
    // Fix wave, round 2: who held transmit when the move was asked, so a
    // dropped move can say whether transmit or the slice changed hands.
    const HolderLookup lookupHolder = m_holder;
    const QByteArray holder = sliceId >= 0 && lookupHolder ? lookupHolder() : QByteArray();
    if (!self) { return; }
    m_pendingHolder = holder;
    if (m_pendingHandoffId == sliceId) {
        return;
    }
    m_pendingHandoffId = sliceId;
    emit pendingHandoffChanged(sliceId);
}

SliceModel* TxSliceArbiter::sliceWithId(int sliceId) const
{
    if (!m_slices) {
        return nullptr;
    }
    for (SliceModel* slice : *m_slices) {
        if (slice && slice->sliceIndex() == sliceId) {
            return slice;
        }
    }
    return nullptr;
}

void TxSliceArbiter::flipTo(SliceModel* target)
{
    const QPointer<TxSliceArbiter> self(this);
    const QPointer<SliceModel> victim(target);
    const int sliceId = target->sliceIndex();
    int oldId = m_txBoundSliceId;
    if (!txBoundSlice()) {
        for (const QPointer<SliceModel>& slice : arbiterSliceSnapshot(*m_slices)) {
            if (slice && slice->isTxSlice()) {
                oldId = slice->sliceIndex();
                break;
            }
        }
    }

    // The ID cache may have been restored before the live flags were
    // normalised, so clear every other slice rather than trusting one
    // positional predecessor.
    for (const QPointer<SliceModel>& slice : arbiterSliceSnapshot(*m_slices)) {
        if (slice && sliceWithId(slice->sliceIndex()) == slice.data() && slice != victim) {
            slice->setTxSlice(false);
            if (!self) { return; }
        }
    }
    if (!victim || sliceWithId(sliceId) != victim.data()) { return; }
    target->setTxSlice(true);
    if (!self) { return; }

    if (!victim || sliceWithId(sliceId) != victim.data()) { return; }
    m_txBoundSliceId = sliceId;
    m_bindPending = false;
    emit txBoundSliceChanged(oldId, sliceId);
}

void TxSliceArbiter::cancelRestore()
{
    m_restoredSliceId = -1;
    ++m_restoreRevision;
}

void TxSliceArbiter::finishRestore()
{
    if (m_remote || m_restoredSliceId < 0) { return; }
    const QPointer<TxSliceArbiter> self(this);
    const int restoredId = m_restoredSliceId;
    // Consume before callbacks: an accepted choice, reload or scope change
    // during the ownership lookup must win, even an already-bound A no-op.
    m_restoredSliceId = -1;
    const quint64 revision = m_restoreRevision;
    const bool eligible = sliceWithId(restoredId)
        && pendingMayLand(restoredId, QByteArray());
    if (!self || m_restoreRevision != revision) { return; }
    if (eligible && sliceWithId(restoredId)) {
        requestHandoff(restoredId);
        return;
    }
    // The completed roster cannot supply the saved target. Retain the live
    // flag (or repair the normal initial fallback), without future replay.
    syncToSliceList();
}

void TxSliceArbiter::save()
{
    if (m_mac.isEmpty() || m_restoredSliceId >= 0) { return; }
    auto& s = AppSettings::instance();
    const QString key = QStringLiteral("hardware/%1/TxBoundSliceId").arg(m_mac);
    s.setValue(key, m_txBoundSliceId);
}

void TxSliceArbiter::load()
{
    if (m_remote || m_mac.isEmpty()) { return; }
    cancelRestore();
    auto& s = AppSettings::instance();
    const QString idKey = QStringLiteral("hardware/%1/TxBoundSliceId").arg(m_mac);
    const QString legacyKey =
        QStringLiteral("hardware/%1/TxBoundSliceIndex").arg(m_mac);

    int restoredId = -1;
    if (s.contains(idKey)) {
        restoredId = s.value(idKey, -1).toInt();
    } else if (s.contains(legacyKey) && m_slices) {
        const int legacyPosition = s.value(legacyKey, -1).toInt();
        if (legacyPosition >= 0 && legacyPosition < m_slices->size()) {
            if (SliceModel* legacySlice = m_slices->at(legacyPosition)) {
                restoredId = legacySlice->sliceIndex();
                s.setValue(idKey, restoredId);
            }
        }
    }

    if (restoredId >= 0) {
        bool liveId = false;
        if (m_slices) {
            for (SliceModel* slice : *m_slices) {
                if (slice && slice->sliceIndex() == restoredId) {
                    liveId = true;
                    break;
                }
            }
        }
        if (liveId) {
            requestHandoff(restoredId);
        } else {
            // The legacy desktop's remaining slices arrive in a queued batch.
            // Keep intent separate: sync must still describe the live TX flag.
            m_restoredSliceId = restoredId;
        }
    }
    syncToSliceList();
}

} // namespace NereusSDR
