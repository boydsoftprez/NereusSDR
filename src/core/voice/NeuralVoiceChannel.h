// no-port-check: NereusSDR-original. HamDV is cited for facts only; no code
// of it is ported.
// =================================================================
// src/core/voice/NeuralVoiceChannel.h  (NereusSDR)
// =================================================================
//
// NereusSDR-original. One slice's NORA V2, PACE V1 or MONDRIAN.
//
// Threads. The channel object lives on the main thread. The decoder runs on
// the channel's decoder thread ("VoiceRx<id>"), the encoder on the Core's one
// encoder thread (VoiceEncodeWorker), and model files are opened one at a time
// on a shared background thread. All of them
// work on an Engine they own together with the channel, so the main thread
// never waits for any of them: closing a channel cuts the Engine loose, and
// what is still running ends by itself and is thrown away.
//
// Modification history (NereusSDR):
//   2026-12-31  J.J. Boyd (KG4VCF)  Created (R-DV-04 to R-DV-07). AI-assisted
//                 implementation via Anthropic Claude Code.
//   2026-12-31  J.J. Boyd (KG4VCF)  Encodes on the Core's one encoder thread
//                 and says whether the mode can carry the callsign. AI-assisted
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

namespace NereusSDR {

class VoiceEncodeWorker;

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
    // The file of the last openAsync(): when opened() comes, the one in use.
    QString modelPath() const { return m_modelPath; }

    // The decoder thread may be started before the model is open; it decodes
    // from then on. stopRxWorker() does not wait for the decoder.
    void startRxWorker() override;
    void stopRxWorker() override;

    // The receiver starts over when the gate opens again.
    void setRxGated(bool gated) override;
    // Nothing of what was fed before this is heard or reported after it.
    void resetRx() override;

    // The station each following over is sent with. An empty callsign sends
    // none, and so does one the mode cannot carry; txIdChecked() says which.
    // An over in hand keeps the station it began with.
    void setTxId(const QString& callsign, const QString& grid);

    // The thread that encodes, the Core's one. A channel that was given none
    // makes its own.
    void setEncoder(std::shared_ptr<VoiceEncodeWorker> encoder);

    // Never wait. `callsign` is not used: these modes send the one of
    // setTxId() from the start of the over.
    bool queueEndOfOver(const QString& callsign, std::function<void()> onSent = {}) override;
    void dropTxAudio() override;
    bool endOfOverQueued() const override { return m_endOfOverQueued; }
    // The over that is ending is still sent, all of it, ahead of the new one.
    // Its onSent is not called.
    void startNextOver() override;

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
    // Whether this mode can send the callsign of setTxId(). True for none.
    // Sent when that is known, again only when it is tried afresh.
    void txIdChecked(bool canSend);

private:
    struct Engine;
    struct RxReport;

    void cancelOpening();
    void deliver(const RxReport& report, quint32 revision);
    void deliverModem(const QByteArray& modem, quint64 over, bool isEnd);
    // An empty `speech` is the end of the over.
    void queueForEncoder(const QByteArray& speech);
    VoiceEncodeWorker& encoder();
    void checkTxId();

    const DSPMode m_mode;
    std::shared_ptr<Engine> m_engine;
    std::shared_ptr<std::atomic<bool>> m_openingCancelled;
    QString m_modelPath;

    std::shared_ptr<VoiceEncodeWorker> m_encoder;
    // The last over txOverStarted() was emitted for.
    quint64 m_txOverHeard{0};
    bool m_endOfOverQueued{false};
    std::function<void()> m_endOfOverSent;
    std::atomic<quint64> m_txDrops{0};
};

}  // namespace NereusSDR
