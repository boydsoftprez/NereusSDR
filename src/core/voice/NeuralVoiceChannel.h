// no-port-check: NereusSDR-original. HamDV is cited for facts only; no code
// of it is ported.
// =================================================================
// src/core/voice/NeuralVoiceChannel.h  (NereusSDR)
// =================================================================
//
// NereusSDR-original. One slice's NORA V2, PACE V1 or MONDRIAN.
//
// Threads. The channel object lives on the main thread. The decoder runs on
// the channel's decoder thread ("VoiceRx<id>"), the encoder on a thread of
// its own ("VoiceTx<id>", started with the first microphone audio), and model
// files are opened one at a time on a shared background thread. All of them
// work on an Engine they own together with the channel, so the main thread
// never waits for any of them: closing a channel cuts the Engine loose, and
// what is still running ends by itself and is thrown away.
//
// Modification history (NereusSDR):
//   2026-12-31  J.J. Boyd (KG4VCF)  Created (R-DV-04 to R-DV-07). AI-assisted
//                 implementation via Anthropic Claude Code.
// =================================================================

#pragma once

#include "core/NereusCoreExport.h"
#include "core/voice/DigitalVoiceChannel.h"
#include "core/voice/VoiceCodec.h"

#include <QByteArray>
#include <QString>

#include <atomic>
#include <functional>
#include <memory>

class QThread;

namespace NereusSDR {

class NEREUS_CORE_EXPORT NeuralVoiceChannel : public DigitalVoiceChannel {
    Q_OBJECT

public:
    // `mode` is NORA2, PACE or MONDRIAN.
    explicit NeuralVoiceChannel(DSPMode mode, QObject* parent = nullptr);
    // Never waits for the decoder, the encoder or a model being opened, and
    // nothing arrives from the channel afterwards.
    ~NeuralVoiceChannel() override;

    DSPMode dspMode() const override { return m_mode; }

    // Open the model in the background, after any that are waiting. Returns
    // at once; opened() or openFailed() follows. Called again, it replaces
    // the model, and only the last call reports.
    void openAsync(const QString& modelPath);

    // The decoder thread may be started before the model is open; it decodes
    // from then on. stopRxWorker() does not wait for the decoder.
    void startRxWorker() override;
    void stopRxWorker() override;

    // The receiver starts over when the gate opens again.
    void setRxGated(bool gated) override;
    // Nothing of what was fed before this is heard or reported after it.
    void resetRx() override;

    // The station each following over is sent with. An empty callsign sends
    // none, and so does one the mode cannot carry.
    void setTxId(const QString& callsign, const QString& grid);

    // Never wait. `callsign` is not used: these modes send the one of
    // setTxId() from the start of the over.
    bool queueEndOfOver(const QString& callsign, std::function<void()> onSent = {}) override;
    void dropTxAudio() override;

    // Microphone audio dropped because the encoder was more than a second
    // behind. Any thread.
    quint64 txDrops() const { return m_txDrops.load(std::memory_order_relaxed); }

#ifdef NEREUS_BUILD_TESTS
    // Replaces VoiceCodec::open for every channel until set to null. Runs on
    // the background thread.
    using Opener = std::function<std::unique_ptr<VoiceCodec>(DSPMode, const QString&)>;
    static void setOpenerForTest(Opener opener);
    // Decode one block on the calling thread; the decoder thread must not be
    // running.
    QByteArray decodeRxBlockForTest(const QByteArray& iqSamples);
#endif

public slots:
    void txEncode(const QByteArray& speechSamples) override;
    void resetTx() override;

signals:
    // The model is open; isActive() is true.
    void opened();
    // The model file is missing or damaged.
    void openFailed();
    // resetRx() was called: what was heard before is over.
    void receiverRestarted();

private:
    struct Engine;
    struct RxReport;

    void cancelOpening();
    void deliver(const RxReport& report, quint32 revision);
    void deliverModem(const QByteArray& modem, quint64 over, bool isEnd);
    // An empty `speech` is the end of the over.
    void queueForEncoder(const QByteArray& speech);
    void retireTxThread();

    const DSPMode m_mode;
    std::shared_ptr<Engine> m_engine;
    std::shared_ptr<std::atomic<bool>> m_openingCancelled;

    std::shared_ptr<QThread> m_txThread;
    bool m_endOfOverQueued{false};
    std::function<void()> m_endOfOverSent;
    std::atomic<quint64> m_txDrops{0};
};

}  // namespace NereusSDR
