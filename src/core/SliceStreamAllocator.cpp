// =================================================================
// src/core/SliceStreamAllocator.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. See SliceStreamAllocator.h for
// the full rationale and Modification history block.
//
// Modification history (NereusSDR):
//   2026-12-23 - Transverters (VHF0-VHF13): a stream belongs to one receive
//                jack. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// =================================================================

#include "core/SliceStreamAllocator.h"

namespace NereusSDR {

namespace {

// Operator wording for a radio whose receivers are all taken.
QString allReceiversInUse(int count)
{
    return count == 1 ? QStringLiteral("The radio's only receiver is in use")
                      : QStringLiteral("All %1 of the radio's receivers are in use").arg(count);
}

} // namespace

void SliceStreamAllocator::configure(int userDdcCount, int maxSlices)
{
    m_streams.clear();
    m_streams.resize(qMax(0, userDdcCount));
    m_maxSlices = qMax(0, maxSlices);
}

void SliceStreamAllocator::activateStream(int streamIndex, double centreHz,
                                          int sampleRateHz)
{
    if (streamIndex < 0 || streamIndex >= m_streams.size()) { return; }
    Stream& s = m_streams[streamIndex];
    s.active       = true;
    s.centreHz     = centreHz;
    s.sampleRateHz = sampleRateHz;
}

void SliceStreamAllocator::setStreamInputKey(int streamIndex, int inputKey)
{
    if (streamIndex < 0 || streamIndex >= m_streams.size()) { return; }
    m_streams[streamIndex].inputKey = inputKey;
}

void SliceStreamAllocator::deactivateStream(int streamIndex)
{
    if (streamIndex < 0 || streamIndex >= m_streams.size()) { return; }
    m_streams[streamIndex].active = false;
    m_streams[streamIndex].inputKey = 0;
}

bool SliceStreamAllocator::windowContains(const Stream& s,
                                          double frequencyHz) const
{
    if (!s.active || s.sampleRateHz <= 0) { return false; }
    const double halfWindow = static_cast<double>(s.sampleRateHz) / 2.0;
    const double offset     = frequencyHz - s.centreHz;
    // Strict both sides. From Thetis console.cs:31920 [v2.10.3.15]:
    //   if (rx2_osc > -sample_rate_rx1 / 2 && rx2_osc < sample_rate_rx1 / 2)
    // MW0LGE [2.7.0.9] only when RX'ing. Fixes issue where multirx would be
    // outside sample area after a tx  [original inline comment from
    // console.cs:31913]
    return offset > -halfWindow && offset < halfWindow;
}

int SliceStreamAllocator::firstFreeStream() const
{
    for (int i = 0; i < m_streams.size(); ++i) {
        if (!m_streams.at(i).active) { return i; }
    }
    return -1;
}

SliceStreamAllocator::Placement SliceStreamAllocator::joinStream(
    int streamIndex, double frequencyHz, int inputKey) const
{
    Placement placement;
    if (streamIndex < 0 || streamIndex >= m_streams.size()
        || !windowContains(m_streams.at(streamIndex), frequencyHz)) {
        // Plain operator wording (R-R3-34); U+00A0 keeps the number and its
        // unit on one line.
        placement.reason = QStringLiteral(
            "The radio receiver this panadapter uses does not cover %1\u00A0MHz. "
            "Retune into its range, or give this receiver a panadapter of its own.")
            .arg(QString::number(frequencyHz / 1.0e6, 'f', 4));
        return placement;
    }
    if (m_streams.at(streamIndex).inputKey != inputKey) {
        placement.reason = QStringLiteral(
            "The radio receiver this panadapter uses is on another receive antenna. "
            "Choose that antenna, or give this receiver a panadapter of its own.");
        return placement;
    }
    placement.outcome = Outcome::JoinedExisting;
    placement.streamIndex = streamIndex;
    placement.shiftOffsetHz = frequencyHz - m_streams.at(streamIndex).centreHz;
    return placement;
}

SliceStreamAllocator::Placement
SliceStreamAllocator::placeSlice(double frequencyHz, int inputKey,
                                 bool preferOwnStream) const
{
    Placement p;

    // Bench report 2026-07-30 (JJ, KG4VCF): "creating a second pan, then
    // retuning the first or second pan causes both to tune... they should be
    // independent." They were not independent because they were not two
    // receivers. A new pan's slice is seeded on the active slice's frequency,
    // which lands inside the active stream's window, so step 1 below shared
    // the DDC. One DDC has one centre and one FFT stream, so the two pans
    // were two views of a single receiver: panning either moved the shared
    // window and both followed, correctly and uselessly.
    //
    // A new pan means a new receiver (operator decision, 2026-07-30), which
    // matches AetherSDR and Thetis RX1/RX2. Adding a slice to a pan that
    // already has one still shares that pan's receiver, so `+RX` keeps
    // costing no hardware.
    //
    // The first fix (PR #293) made this a preference: try for a spare DDC,
    // fall back to sharing when none is free, on the reasoning that a coupled
    // pan beats no pan. The 2026-08-01 HL2 bench (PR #311) showed that is the
    // wrong trade. The fallback reintroduces the coupled pans this flag exists
    // to prevent, and it does so silently, at exactly the moment the operator
    // is most likely to blame the radio. On a 2-DDC board "no third
    // independent window" is simply the truth, and a toast that says so beats
    // a third pan that lies. Hence the skip below rather than an early claim.

    // 1. Prefer sharing: an active stream on the same receive input whose
    //    window already covers this frequency costs no extra DDC and no
    //    extra bus bandwidth.
    //
    //    Skipped when the caller asked for its own window. See the header for
    //    why a pan and a slice want different answers here.
    bool coveredOnAnotherInput = false;
    if (!preferOwnStream) {
        for (int i = 0; i < m_streams.size(); ++i) {
            if (!windowContains(m_streams.at(i), frequencyHz)) { continue; }
            if (m_streams.at(i).inputKey != inputKey) {
                coveredOnAnotherInput = true;
            } else {
                p.outcome       = Outcome::JoinedExisting;
                p.streamIndex   = i;
                p.shiftOffsetHz = frequencyHz - m_streams.at(i).centreHz;
                return p;
            }
        }
    }

    // 2. Otherwise claim a free DDC and centre it on the slice.
    const int free = firstFreeStream();
    if (free >= 0) {
        p.outcome           = Outcome::NewStream;
        p.streamIndex       = free;
        p.shiftOffsetHz     = 0.0;
        p.newStreamCentreHz = frequencyHz;
        return p;
    }

    // 3. Every DDC is in use. Thetis would simply disable Multi-RX here
    //    (console.cs:31924); we surface the hardware limit instead so the UI
    //    can explain it.
    p.outcome = Outcome::Rejected;
    if (preferOwnStream) {
        // Distinct wording: nothing is wrong with the frequency here, the
        // radio simply has no spare receiver to give this pan. Reusing the
        // "none covers" phrasing would send the operator off retuning, which
        // cannot help.
        // Plain operator wording (R-R3-34): the radio's hardware receivers
        // are "the radio's receivers"; no internal names.
        p.reason = allReceiversInUse(m_streams.size())
            + QStringLiteral(", so a new panadapter cannot have its own. Close a "
                             "panadapter, or add this receiver to an existing "
                             "panadapter instead.");
    } else if (coveredOnAnotherInput) {
        // Retuning would not help here: a receiver covers the frequency, but
        // on another antenna.
        p.reason = allReceiversInUse(m_streams.size())
            + (m_streams.size() == 1
                   ? QStringLiteral(" and it is on another receive antenna. Choose that "
                                    "antenna for both, or close the other slice.")
                   : QStringLiteral(" and none that covers ")
                         + QString::number(frequencyHz / 1.0e6, 'f', 4)
                         + QStringLiteral("\u00A0MHz is on this receive antenna. Choose the "
                                          "antenna one of them uses, or close another "
                                          "receiver."));
    } else {
        // U+00A0 keeps the number and its unit on one line.
        p.reason = allReceiversInUse(m_streams.size())
            + (m_streams.size() == 1 ? QStringLiteral(" and it does not cover ")
                                     : QStringLiteral(" and none of them covers "))
            + QString::number(frequencyHz / 1.0e6, 'f', 4)
            + QStringLiteral("\u00A0MHz. Retune or close another receiver, or choose "
                             "a higher sample rate so each one covers more.");
    }
    return p;
}

SliceStreamAllocator::Placement
SliceStreamAllocator::retuneSlice(int currentStream,
                                  bool soleOccupant,
                                  bool ddcPinned,
                                  double frequencyHz,
                                  int inputKey) const
{
    Placement p;

    const bool haveStream =
        currentStream >= 0 && currentStream < m_streams.size();
    const bool inWindow =
        haveStream && windowContains(m_streams.at(currentStream), frequencyHz);

    // Sole occupant: no other slice depends on this window, so the DDC
    // follows the slice. Checked BEFORE the window test, because a lone
    // slice belongs on its DDC centre where it has the full half-rate of
    // headroom in both directions, not parked at an arbitrary offset left
    // over from wherever the stream happened to be claimed.
    //
    // The CTUN pin holds this back only while the slice is still inside the
    // window -- which is exactly what CTUN is for. Once the slice leaves,
    // the panadapter has to jump regardless (MainWindow's band-jump handler
    // drops the lock and re-centres for precisely this case), so keeping the
    // stream parked achieves nothing and costs a DDC: the slice would
    // migrate away and leave its old stream with no occupants at all.
    //
    // Bench defect, ANAN-G2E 2026-07-26: that migration left the enable mask
    // as DDC0 + DDC2 with a hole at DDC1, and the second pan went dead.
    if (haveStream && soleOccupant && (!ddcPinned || !inWindow)) {
        p.outcome           = Outcome::RetunedStream;
        p.streamIndex       = currentStream;
        p.shiftOffsetHz     = 0.0;
        p.newStreamCentreHz = frequencyHz;
        return p;
    }

    // Still inside its own window and on its receiver's input: nothing moves
    // but the shift oscillator. Alone (and pinned, by here), the slice takes
    // the receiver to a new input with it.
    if (inWindow
        && (soleOccupant || m_streams.at(currentStream).inputKey == inputKey)) {
        p.outcome       = Outcome::JoinedExisting;
        p.streamIndex   = currentStream;
        p.shiftOffsetHz = frequencyHz - m_streams.at(currentStream).centreHz;
        return p;
    }

    // Outside it, or on another input, and the receiver belongs to someone
    // else too: this slice must leave. Same policy as a fresh placement.
    return placeSlice(frequencyHz, inputKey);
}

std::optional<SliceStreamAllocator::Placement>
SliceStreamAllocator::rejoinStream(int currentStream, double frequencyHz,
                                   int inputKey,
                                   const QVector<int>& candidateStreams) const
{
    if (currentStream < 0 || currentStream >= m_streams.size()
        || !m_streams.at(currentStream).active) {
        return std::nullopt;
    }
    // Freeing a stream below an active one leaves a gap in the DDC enable
    // mask (the 2026-07-26 G2E bench; see retuneSlice).
    if (highestActiveStream() != currentStream) {
        return std::nullopt;
    }
    const int rateHz = m_streams.at(currentStream).sampleRateHz;
    for (const int candidate : candidateStreams) {
        if (candidate == currentStream || candidate < 0 || candidate >= m_streams.size()) {
            continue;
        }
        const Stream& s = m_streams.at(candidate);
        // The same rate, so the slice's channel keeps its geometry and the
        // pan its width; a different rate keeps today's own-receiver retune.
        if (!s.active || s.sampleRateHz <= 0 || s.sampleRateHz != rateHz
            || s.inputKey != inputKey) {
            continue;
        }
        const double inner =
            static_cast<double>(s.sampleRateHz) / 2.0 * kRejoinHalfWindowFraction;
        const double offset = frequencyHz - s.centreHz;
        if (offset > -inner && offset < inner) {
            Placement p;
            p.outcome       = Outcome::JoinedExisting;
            p.streamIndex   = candidate;
            p.shiftOffsetHz = offset;
            return p;
        }
    }
    return std::nullopt;
}

bool SliceStreamAllocator::canFoldDown(int lowerStream, double lowerCentreHz,
                                       int higherStream,
                                       const QVector<double>& frequenciesHz) const
{
    if (lowerStream < 0 || higherStream <= lowerStream || higherStream >= m_streams.size()
        || frequenciesHz.isEmpty()) {
        return false;
    }
    const Stream& lower = m_streams.at(lowerStream);
    const Stream& higher = m_streams.at(higherStream);
    // Only the highest active stream is freed, so the enable mask keeps no
    // gap (the 2026-07-26 G2E bench; see retuneSlice).
    if (!lower.active || !higher.active || highestActiveStream() != higherStream) {
        return false;
    }
    // The same rate, so the moving slices' channels keep their geometry.
    if (lower.sampleRateHz <= 0 || lower.sampleRateHz != higher.sampleRateHz) {
        return false;
    }
    const double inner =
        static_cast<double>(lower.sampleRateHz) / 2.0 * kRejoinHalfWindowFraction;
    for (const double f : frequenciesHz) {
        const double offset = f - lowerCentreHz;
        if (!(offset > -inner && offset < inner)) {
            return false;
        }
    }
    return true;
}

int SliceStreamAllocator::highestActiveStream() const
{
    for (int i = m_streams.size() - 1; i >= 0; --i) {
        if (m_streams.at(i).active) { return i; }
    }
    return -1;
}

int SliceStreamAllocator::activeStreamCount() const
{
    int n = 0;
    for (const Stream& s : m_streams) {
        if (s.active) { ++n; }
    }
    return n;
}

bool SliceStreamAllocator::isStreamActive(int streamIndex) const
{
    if (streamIndex < 0 || streamIndex >= m_streams.size()) { return false; }
    return m_streams.at(streamIndex).active;
}

double SliceStreamAllocator::streamCentreHz(int streamIndex) const
{
    if (streamIndex < 0 || streamIndex >= m_streams.size()) { return 0.0; }
    return m_streams.at(streamIndex).centreHz;
}

int SliceStreamAllocator::streamSampleRateHz(int streamIndex) const
{
    if (streamIndex < 0 || streamIndex >= m_streams.size()) { return 0; }
    return m_streams.at(streamIndex).sampleRateHz;
}

int SliceStreamAllocator::streamInputKey(int streamIndex) const
{
    if (streamIndex < 0 || streamIndex >= m_streams.size()) { return 0; }
    return m_streams.at(streamIndex).inputKey;
}

} // namespace NereusSDR
