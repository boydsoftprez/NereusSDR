// no-port-check: NereusSDR-original. HamDV is cited for facts only; no code
// of it is ported.
// =================================================================
// src/core/voice/VoiceCodec.h  (NereusSDR)
// =================================================================
//
// NereusSDR-original. One interface over the libraries of NORA V2, PACE V1
// and MONDRIAN (third_party/nora, pace and mondrian), which all have the same
// nine calls.
//
// Modification history (NereusSDR):
//   2026-12-31  J.J. Boyd (KG4VCF)  Created (R-DV-04, R-DV-06). AI-assisted
//                 implementation via Anthropic Claude Code.
// =================================================================

#pragma once

#include "core/NereusCoreExport.h"
#include "core/WdspTypes.h"

#include <QString>

#include <memory>
#include <vector>

namespace NereusSDR {

struct VoiceStatus {
    bool sync{false};      // a signal is being followed
    float snrDb{0.0f};     // in 3 kHz
    float offsetHz{0.0f};
    QString callsign;      // empty until it is read
    QString grid;          // empty unless heard
};

// One encoder and one decoder of a mode. For one thread at a time. A call can
// take tens of milliseconds and 100 kB of stack: never on the audio thread or
// the main thread.
class NEREUS_CORE_EXPORT VoiceCodec {
public:
    static constexpr int kSpeechRate = 16000;
    static constexpr int kModemRate = 8000;
    // The step all three work in, 120 ms.
    static constexpr int kStepSpeech16k = 1920;
    static constexpr int kStepModem8k = 960;

    // Loads the model file, which can take most of a second on a small
    // computer. Null when `mode` is none of the three, or when the file is
    // missing or damaged.
    static std::unique_ptr<VoiceCodec> open(DSPMode mode, const QString& modelPath);
    virtual ~VoiceCodec();

    // The station sent with each over from the next resetTx() on; an empty
    // callsign sends none. False when this mode cannot send the callsign;
    // the voice is then sent without one.
    virtual bool setTxId(const QString& callsign, const QString& grid) = 0;
    // Begin an over.
    virtual void resetTx() = 0;
    // Any `n`. `modem8k` is replaced by what this call gave, often nothing.
    virtual void encode(const float* speech16k, int n, std::vector<float>& modem8k) = 0;
    // The last of the voice and the end marker, all of which must be sent.
    virtual void encodeEnd(std::vector<float>& modem8k) = 0;

    // Begin listening afresh.
    virtual void resetRx() = 0;
    // Any `n`. `speech16k` is replaced by what this call gave: usually
    // nothing or one step, and up to seconds when a signal has been found.
    virtual void decode(const float* modem8k, int n, std::vector<float>& speech16k) = 0;
    // Of the receiver, as of the last decode().
    virtual VoiceStatus status() const = 0;

protected:
    VoiceCodec() = default;
    VoiceCodec(const VoiceCodec&) = delete;
    VoiceCodec& operator=(const VoiceCodec&) = delete;
};

}  // namespace NereusSDR
