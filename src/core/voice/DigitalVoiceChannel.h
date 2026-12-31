// no-port-check: NereusSDR-original. The members came out of RadeChannel,
// which keeps the attribution for the RADE code itself.
// =================================================================
// src/core/voice/DigitalVoiceChannel.h  (NereusSDR)
// =================================================================
//
// NereusSDR-original. What every digital voice channel of a slice has,
// whichever encoder and decoder it runs: the signals, the decoder thread fed
// by the DSP thread, the gate while the slice transmits, and the selection of
// the slice that transmits. RadeChannel runs RADE; NeuralVoiceChannel runs
// NORA V2, PACE V1 or MONDRIAN.
//
// Modification history (NereusSDR):
//   2026-12-31  J.J. Boyd (KG4VCF)  endOfOverQueued, startNextOver and
//                 txOverStarted (R-DV-09). AI-assisted implementation via
//                 Anthropic Claude Code.
//   2026-12-31  J.J. Boyd (KG4VCF)  Taken out of RadeChannel, unchanged, for
//                 the channel of NORA V2, PACE V1 and MONDRIAN (R-DV-04).
//                 AI-assisted implementation via Anthropic Claude Code.
// =================================================================

#pragma once

#include "core/audio/WaveformPublisher.h"
#include "core/NereusCoreExport.h"
#include "core/WdspTypes.h"

#include <QByteArray>
#include <QObject>
#include <QString>

#include <atomic>
#include <functional>
#include <memory>

namespace NereusSDR {

class RadeRxBridge;
class RadeRxWorker;

// Lives on the main thread. Unless a member says otherwise, call it there.
class NEREUS_CORE_EXPORT DigitalVoiceChannel : public QObject {
    Q_OBJECT

public:
    explicit DigitalVoiceChannel(QObject* parent = nullptr);
    // A subclass stops its decoder thread in its own destructor, before the
    // state that thread uses goes.
    ~DigitalVoiceChannel() override;

    virtual DSPMode dspMode() const = 0;

    // The codec is open: the channel decodes and encodes. Any thread.
    // From AetherSDR src/core/RADEEngine.cpp:108-115 [@0cd4559]
    bool isActive() const { return m_active.load(); }
    // The decoder follows a signal. Any thread.
    // From AetherSDR src/core/RADEEngine.cpp:117-124 [@0cd4559]
    bool isSynced() const { return m_synced.load(); }

    // The slice this channel decodes for; named in the log and in the decoder
    // thread's name. -1 until set. Set it before startRxWorker().
    void setChannelId(int id) { m_channelId.store(id, std::memory_order_relaxed); }
    int channelId() const { return m_channelId.load(std::memory_order_relaxed); }

    // Start this channel's decoder thread (idempotent), and stop it.
    // RADE's stopRxWorker waits for the block being decoded.
    virtual void startRxWorker() = 0;
    virtual void stopRxWorker();
    bool rxWorkerRunning() const;
    // The rings the DSP thread feeds and reads back; null when the decoder
    // thread is not running.
    std::shared_ptr<RadeRxBridge> rxBridge() const;

    // While gated, received blocks are taken but not decoded (the slice is
    // transmitting).
    virtual void setRxGated(bool gated);
    bool rxGated() const { return m_rxGated.load(std::memory_order_acquire); }

    // Only the selected channel encodes microphone audio: RadioModel selects
    // the TX slice's channel and deselects every other. Default selected, so
    // a lone channel behaves as before. Any thread.
    void setTxSelected(bool selected) { m_txSelected.store(selected, std::memory_order_release); }
    bool txSelected() const { return m_txSelected.load(std::memory_order_acquire); }

    // Start the receiver over: after a change of frequency. RADE does
    // nothing here; it finds the next station by itself.
    virtual void resetRx() {}

    // Drop the over being encoded, all of it, and be ready for the next one.
    // resetTx() is the operator's action, dropTxAudio() the unkey's.
    virtual void dropTxAudio() = 0;

    // Encode what is waiting, then the end of the over; `onSent` runs on this
    // object's thread right after the last txModemReady. Until dropTxAudio()
    // or resetTx() no more speech is taken; either of them cancels an end
    // that has not gone out, with its `onSent`. False, and nothing is sent,
    // when the channel is not active.
    virtual bool queueEndOfOver(const QString& callsign, std::function<void()> onSent = {}) = 0;
    // queueEndOfOver() was called for the over in hand.
    virtual bool endOfOverQueued() const = 0;
    // The operator keyed again while the over was ending: take speech for a
    // new one. RADE's end is encoded by then; what is left in the encoder is
    // dropped.
    virtual void startNextOver() { dropTxAudio(); }

    // The decoded speech, for the waveform displays.
    WaveformPublisher* speechWaveformPublisher() { return &m_speechWaveform; }

#ifdef NEREUS_BUILD_TESTS
    // Until every block handed to the decoder thread has been taken.
    bool waitRxIdleForTest(int timeoutMs);
    // Runs on the decoder thread before each block; a test can block in it.
    void setRxStallHookForTest(std::function<void()> hook);
    // The decoder thread's id, null when it is not running.
    Qt::HANDLE rxThreadIdForTest() const;
    QString rxThreadNameForTest() const;
#endif

public slots:
    // Microphone audio of the over, 16 kHz mono int16.
    virtual void txEncode(const QByteArray& speechSamples) = 0;
    virtual void resetTx() = 0;

signals:
    // Decoded speech, 24 kHz stereo float32, one frame for each frame of the
    // block it answers. Emitted on the decoder thread.
    void rxSpeechReady(const QByteArray& pcm);

    // Encoded signal, 24 kHz stereo float32, ready for the TX I/Q output
    // stage.
    void txModemReady(const QByteArray& iq);

    // The next txModemReady() is the first of an over. Emitted by NORA V2,
    // PACE V1 and MONDRIAN.
    void txOverStarted();

    // The decoder found or lost a signal. Emitted on every change.
    void syncChanged(bool synced);

    // Signal-to-noise ratio in dB as the decoder reports it.
    void snrChanged(float snrDb);

    // Carrier-frequency offset in Hz as the decoder reports it (used by the
    // panadapter overlay to draw a sync mark).
    void freqOffsetChanged(float hz);

    // The station heard: callsign and Maidenhead grid square. The grid is
    // empty when it was not heard; FreeDV's end-of-over frame has none.
    // Both empty in NORA V2, PACE V1 and MONDRIAN: another over began, and its
    // station is not known yet.
    void rxTextDecoded(const QString& callsign, const QString& grid);

protected:
    std::atomic<bool> m_active{false};
    std::atomic<bool> m_synced{false};
    std::atomic<int>  m_channelId{-1};
    std::atomic<bool> m_rxGated{false};
    std::atomic<bool> m_txSelected{true};

    WaveformPublisher m_speechWaveform{WaveformKind::DecodedSpeech, 24000};

    // The decoder thread.
    std::unique_ptr<RadeRxWorker> m_rxWorker;
};

}  // namespace NereusSDR
