// =================================================================
// src/core/SliceStreamAllocator.h  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original policy class. The window-fit rule
// ports Thetis console.cs:31913-31925 [v2.10.3.15]; the stream topology
// mirrors ChannelMaster cmaster.h:75-82 (one _rcvr drives cmMAXSubRcvr
// channels off one I/Q input). Thetis has no equivalent allocator
// because it hard-codes RX1 -> DDC2 and RX2 -> DDC3; NereusSDR
// allocates across every user DDC the SKU has.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-07-24  J.J. Boyd / KG4VCF  Phase 3F Sub-Epic I Task 2.
//                                    Slice-to-DDC-stream placement
//                                    policy. AI-assisted transformation
//                                    via Anthropic Claude Code.
//   2026-09-24  J.J. Boyd / KG4VCF  Receiver and transmit gaps plan
//                                    Task 1: the stored slice ceiling is
//                                    now read (maxSlices()), so
//                                    every path that adds a slice keeps
//                                    to it. AI-assisted transformation
//                                    via Anthropic Claude Code.
//   2026-10-22  J.J. Boyd / KG4VCF  rejoinStream: a lone slice that tunes
//                                    well inside another receiver's window
//                                    goes back onto it (JJ's ruling
//                                    2026-10-22). AI-assisted via
//                                    Anthropic Claude Code.
//   2026-10-22  J.J. Boyd / KG4VCF  rejoinStream frees only the highest
//                                    active stream; canFoldDown moves the
//                                    higher receiver's slices down instead,
//                                    so no rejoin leaves a gap in the DDC
//                                    enable mask. AI-assisted via Anthropic
//                                    Claude Code.
//   2026-12-22  J.J. Boyd / KG4VCF  Transverters (VHF0-VHF13): each stream
//                                    has an input key, and only slices with
//                                    that key share it. AI-assisted via
//                                    Claude Code.
// =================================================================
#pragma once

#include <QString>
#include <QVector>

#include <optional>

namespace NereusSDR {

/// Decides which DDC stream should host a slice at a given frequency.
///
/// A stream is one hardware DDC plus its receiver, FFT engine, panadapter
/// window, and noise blanker. Slices bind to a stream many-to-one: any
/// number whose frequencies fall inside the stream's window share its I/Q
/// (ChannelMaster cmaster.h:75-82 [v2.10.3.15]: one `_rcvr`, one noise
/// blanker, one panadapter, but `audio[cmMAXSubRcvr]`).
///
/// A stream hears one receive input, so slices share it only when they are
/// on the same one. The caller names the input with an `inputKey`: equal
/// keys may share, different keys never do. What the number means is the
/// caller's (RadioModel::inputKeyForSlice); 0 for every slice means the
/// radio has one input and frequency alone decides.
///
/// Pure policy: no Qt signals, no hardware, no WDSP. Everything it needs
/// is passed in, so the whole decision surface is unit-testable.
class SliceStreamAllocator {
public:
    enum class Outcome {
        JoinedExisting,   ///< Fits an active stream's window; set shift only.
        NewStream,        ///< Claimed a free DDC, centred on the slice.
        RetunedStream,    ///< Sole occupant; moved its stream's centre instead.
        Rejected          ///< No stream fits and none free. `reason` explains.
    };

    struct Placement {
        Outcome outcome{Outcome::Rejected};
        int     streamIndex{-1};
        double  shiftOffsetHz{0.0};     ///< slice freq minus stream centre
        double  newStreamCentreHz{0.0}; ///< set for NewStream / RetunedStream
        QString reason;                 ///< human-readable, for Rejected
    };

    /// Size the allocator to the connected SKU. Clears all stream state.
    /// `maxSlices` is the slice ceiling: one WDSP channel is opened per
    /// slice id below it, so a slice past it would have no demodulator.
    void configure(int userDdcCount, int maxSlices);

    /// The slice ceiling handed to configure(). RadioModel checks it before
    /// placement on every path that mints a slice (addSlice) and closes
    /// slices past it at connect (closeSlicesPastChannelLimit): a slice
    /// past the ceiling is refused no matter how well its frequency fits an
    /// existing window, because sharing a window saves a DDC but never a
    /// demodulator channel.
    int  maxSlices() const { return m_maxSlices; }

    /// Mark a stream active at a centre frequency and sample rate. Its input
    /// key stays as it was: 0 for an idle stream unless setStreamInputKey
    /// set it.
    void activateStream(int streamIndex, double centreHz, int sampleRateHz);

    /// The receive input the stream's slices are on. Set it with every
    /// placement taken: a sole occupant may bring a new key to its stream.
    void setStreamInputKey(int streamIndex, int inputKey);

    /// Mark a stream idle (its last slice went away). Its key returns to 0.
    void deactivateStream(int streamIndex);

    /// Where should a brand-new slice at `frequencyHz` go?
    ///
    /// `preferOwnStream` distinguishes what the caller is actually asking
    /// for. Adding a SLICE means "demodulate this frequency", and sharing an
    /// existing window is the best answer: it costs no DDC and no bus
    /// bandwidth. Adding a PAN means "give me another window", and sharing
    /// silently defeats it, because every pan is recentred on its stream
    /// (MainWindow::applyStreamWindowToPan), so two pans on one stream are
    /// two views of the same span and move together.
    ///
    /// Bench-caught 2026-08-01 (J.J. Boyd, KG4VCF): a second pan added while
    /// the first was on 20m tuned in lockstep with it. A new slice is seeded
    /// at the active slice's frequency (RadioModel::addSlice), so it landed
    /// inside that window every time and the sharing scan absorbed it. Taking
    /// the pan to another band and back repaired it, because leaving forced a
    /// fresh stream and returning it was the sole occupant.
    ///
    /// With `preferOwnStream` the sharing scan is skipped entirely: claim a
    /// free DDC or refuse. Refusing is deliberate. Falling back to sharing
    /// would reintroduce the coupled pans this flag exists to prevent, and on
    /// a 2-DDC board "no third independent window" is the truth.
    ///
    /// Only a stream with this `inputKey` is shared.
    Placement placeSlice(double frequencyHz, int inputKey,
                         bool preferOwnStream = false) const;
    // The older (frequency, preferOwnStream) call would pass its bool as the key.
    Placement placeSlice(double frequencyHz, bool preferOwnStream) const = delete;
    // Restore a later member of a known pan onto that pan's existing window.
    // Refuse an out-of-window frequency, or another receive input, without
    // borrowing a different pan.
    Placement joinStream(int streamIndex, double frequencyHz, int inputKey) const;

    /// Where should an existing slice go after retuning to `frequencyHz`, or
    /// after changing receive input at the same frequency?
    ///
    /// A sole occupant takes its stream along to a new `inputKey`. A slice
    /// that shares its stream leaves it when the key differs, in or out of
    /// the window.
    ///
    /// Two separate facts decide whether the stream's centre may move, and
    /// they are NOT interchangeable -- they were a single `mayRetuneStream`
    /// flag until the 2026-07-26 G2E bench, and conflating them cost a DDC.
    ///
    /// `soleOccupant`: no other slice depends on this window. A lone slice
    /// belongs on its DDC centre, so the DDC follows it
    /// (Outcome::RetunedStream). A shared window cannot move, so a slice
    /// leaving it must migrate to another DDC.
    ///
    /// `ddcPinned`: CTUN is holding the window still deliberately. This
    /// applies only while the slice stays INSIDE the window -- that is the
    /// whole point of CTUN, the panadapter must not slide under the
    /// operator as the VFO moves. Once the slice leaves the window the pan
    /// has to jump regardless, so the pin is moot: honouring it there would
    /// migrate a lone slice off a stream that is about to go idle anyway,
    /// leaving a hole in the DDC enable mask.
    ///
    /// Callers withhold it in two cases: other slices depend on this
    /// window, or the DDC is pinned for CTUN (RadioModel reads
    /// ReceiverManager::ddcFrequencyLocked for exactly this).
    Placement retuneSlice(int currentStream,
                          bool soleOccupant,
                          bool ddcPinned,
                          double frequencyHz,
                          int inputKey) const;

    /// How far inside another stream's window a lone slice must sit before
    /// it rejoins that stream: within this fraction of the half window, so
    /// the inner 80% of the span. A slice leaves a shared window only at its
    /// edge (windowContains), so the band between the two is hysteresis: a
    /// slice tuned a hertz either side of an edge cannot bounce between a
    /// receiver of its own and the shared one on every step.
    static constexpr double kRejoinHalfWindowFraction = 0.8;

    /// Should a slice that is alone on `currentStream`, retuning to
    /// `frequencyHz`, go back onto another receiver instead of moving its
    /// own? JJ's ruling 2026-10-22: two slices on one pan share a receiver
    /// again when one tunes into the other's range, so the pan keeps its
    /// history as the operator clicks between them.
    ///
    /// The first of `candidateStreams` (other than `currentStream`) that is
    /// active, runs at `currentStream`'s rate, has this `inputKey`, and holds
    /// `frequencyHz` within kRejoinHalfWindowFraction of its half window. The placement is
    /// JoinedExisting there with only the shift set: that stream's centre and
    /// rate do not change, so its occupants hear nothing new. nullopt when
    /// none qualifies, or `currentStream` is not active; the caller then
    /// keeps the retune it had.
    ///
    /// Only when `currentStream` is the highest active stream, so freeing it
    /// never leaves a gap in the DDC enable mask (the 2026-07-26 G2E bench:
    /// a hole at DDC1 and a dead second pan; see retuneSlice). A lone slice
    /// on a lower stream is handled the other way round (canFoldDown).
    ///
    /// The caller decides which streams are candidates (the same pan, the
    /// same receive input and the same C-Tune pin; see
    /// RadioModel::rejoinCandidateStreams) and asks only for a slice whose
    /// retune would otherwise move its own receiver (Outcome::RetunedStream).
    std::optional<Placement> rejoinStream(int currentStream, double frequencyHz,
                                          int inputKey,
                                          const QVector<int>& candidateStreams) const;

    /// JJ's ruling 2026-10-22, the other way round: a lone slice on
    /// `lowerStream` retunes its receiver to `lowerCentreHz`, and the slices
    /// on `higherStream` (their frequencies in `frequenciesHz`) could all go
    /// down onto it, freeing `higherStream`. True only when `higherStream` is
    /// above `lowerStream` and is the highest active stream (so freeing it
    /// leaves no gap in the DDC enable mask), both are active at one rate,
    /// and every frequency sits within kRejoinHalfWindowFraction of the half
    /// window centred on `lowerCentreHz` at that rate. Receive inputs are the
    /// caller's to compare: `lowerStream` may be about to change its own.
    bool canFoldDown(int lowerStream, double lowerCentreHz, int higherStream,
                     const QVector<double>& frequenciesHz) const;

    /// The highest active stream, or -1 when none is.
    int  highestActiveStream() const;

    int  streamCount() const { return m_streams.size(); }
    int  activeStreamCount() const;
    bool isStreamActive(int streamIndex) const;
    double streamCentreHz(int streamIndex) const;
    int  streamSampleRateHz(int streamIndex) const;
    int  streamInputKey(int streamIndex) const;

    /// Default rate for a newly claimed stream. Callers override per SKU.
    void setDefaultSampleRateHz(int rateHz) { m_defaultRateHz = rateHz; }

private:
    struct Stream {
        bool   active{false};
        double centreHz{0.0};
        int    sampleRateHz{0};
        int    inputKey{0};
    };

    /// True when `frequencyHz` is strictly inside the stream's window.
    /// Strict on both sides, matching Thetis console.cs:31920 [v2.10.3.15].
    /// A slice exactly at the Nyquist edge is aliased, so it does not fit.
    bool windowContains(const Stream& s, double frequencyHz) const;

    int firstFreeStream() const;

    QVector<Stream> m_streams;
    int m_maxSlices{0};
    int m_defaultRateHz{192000};
};

} // namespace NereusSDR
