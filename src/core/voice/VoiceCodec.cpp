// no-port-check: NereusSDR-original. See VoiceCodec.h.
// =================================================================
// src/core/voice/VoiceCodec.cpp  (NereusSDR)
// =================================================================
//
// Modification history (NereusSDR):
//   2026-12-31  J.J. Boyd (KG4VCF)  Created (R-DV-04, R-DV-06). AI-assisted
//                 implementation via Anthropic Claude Code.
// =================================================================

#include "core/voice/VoiceCodec.h"

#include "core/ModelPaths.h"

#include "mondrian.h"
#include "nora2.h"
#include "pace.h"

#include <QLoggingCategory>

namespace NereusSDR {

namespace {

Q_LOGGING_CATEGORY(lcVoiceCodec, "nereus.voicecodec")

// What differs between the three: names, and the room each call needs.

struct Nora {
    using Handle = nora2_t;
    using Status = nora2_status_t;
    static constexpr auto openModel = nora2_open;
    static constexpr auto close = nora2_close;
    static constexpr auto txSetId = nora2_tx_set_id;
    static constexpr auto txReset = nora2_tx_reset;
    static constexpr auto tx = nora2_tx;
    static constexpr auto txEnd = nora2_tx_end;
    static constexpr auto rxReset = nora2_rx_reset;
    static constexpr auto rx = nora2_rx;
    static constexpr auto rxStatus = nora2_rx_status;
    // From third_party/nora/nora2.h: "out needs room for n/2 + 1024 samples",
    // "out needs room for 6144 samples".
    static constexpr int txRoom(int n) { return n / 2 + 1024; }
    static constexpr int kTxEndRoom = 6144;
    static constexpr int rxRoom(int n) { return NORA2_RX_MAX_OUT(n); }
    static constexpr bool kKeepsCallsign = false;
    // nora2_rx_reset() leaves it, and the next lock clears it (rx.inc:454-462
    // and 724), so in between it is the last station's.
    static constexpr bool kResetKeepsCallsign = true;
    static constexpr bool kOldCallsignReturns = false;
};

struct Pace {
    using Handle = pace_t;
    using Status = pace_status_t;
    static constexpr auto openModel = pace_open;
    static constexpr auto close = pace_close;
    static constexpr auto txSetId = pace_tx_set_id;
    static constexpr auto txReset = pace_tx_reset;
    static constexpr auto tx = pace_tx;
    static constexpr auto txEnd = pace_tx_end;
    static constexpr auto rxReset = pace_rx_reset;
    static constexpr auto rx = pace_rx;
    static constexpr auto rxStatus = pace_rx_status;
    static constexpr int txRoom(int n) { return PACE_TX_MAX_OUT(n); }
    static constexpr int kTxEndRoom = PACE_TX_END_MAX_OUT;
    static constexpr int rxRoom(int n) { return PACE_RX_MAX_OUT(n); }
    // Kept after the over until the next one begins, and cleared then.
    static constexpr bool kKeepsCallsign = false;
    static constexpr bool kResetKeepsCallsign = false;
    // After an over whose callsign was not read, the status has the one from
    // before again (pace.c:275).
    static constexpr bool kOldCallsignReturns = true;
};

struct Mondrian {
    using Handle = mondrian_t;
    using Status = mondrian_status_t;
    static constexpr auto openModel = mondrian_open;
    static constexpr auto close = mondrian_close;
    static constexpr auto txSetId = mondrian_tx_set_id;
    static constexpr auto txReset = mondrian_tx_reset;
    static constexpr auto tx = mondrian_tx;
    static constexpr auto txEnd = mondrian_tx_end;
    static constexpr auto rxReset = mondrian_rx_reset;
    static constexpr auto rx = mondrian_rx;
    static constexpr auto rxStatus = mondrian_rx_status;
    // From third_party/mondrian/mondrian.h: "out needs room for n/2 + 1024
    // samples", "out needs room for 2048 samples".
    static constexpr int txRoom(int n) { return n / 2 + 1024; }
    static constexpr int kTxEndRoom = 2048;
    static constexpr int rxRoom(int n) { return MONDRIAN_RX_MAX_OUT(n); }
    // The receiver never forgets the last callsign it read.
    static constexpr bool kKeepsCallsign = true;
    static constexpr bool kResetKeepsCallsign = false;
    static constexpr bool kOldCallsignReturns = false;
};

// A receiver that keeps the last callsign is reset after this long without a
// signal, so that the next station never appears under the last one's name.
// HamDV's time: src/vocoders/NineCallCodec.h, NineCallCodec::rx [@1ccbde3e].
constexpr int kForgetCallsignSamples8k = VoiceCodec::kModemRate;

template <typename Api>
class LibraryCodec final : public VoiceCodec {
public:
    explicit LibraryCodec(typename Api::Handle* handle)
        : m_handle(handle)
    {
        Api::txReset(m_handle.get());
        Api::rxReset(m_handle.get());
    }

    bool setTxId(const QString& callsign, const QString& grid) override
    {
        return Api::txSetId(m_handle.get(), callsign.toLatin1().constData(),
                            grid.toLatin1().constData()) == 0;
    }

    void resetTx() override { Api::txReset(m_handle.get()); }

    void encode(const float* speech16k, int n, std::vector<float>& modem8k) override
    {
        reserve(m_txOut, Api::txRoom(n));
        const int got = Api::tx(m_handle.get(), speech16k, n, m_txOut.data());
        modem8k.assign(m_txOut.begin(), m_txOut.begin() + got);
    }

    void encodeEnd(std::vector<float>& modem8k) override
    {
        reserve(m_txOut, Api::kTxEndRoom);
        const int got = Api::txEnd(m_handle.get(), m_txOut.data());
        modem8k.assign(m_txOut.begin(), m_txOut.begin() + got);
    }

    void resetRx() override
    {
        Api::rxReset(m_handle.get());
        m_samplesWithoutSync = 0;
        m_syncSinceReset = false;
        m_followed = false;
        m_lastCallsign.clear();
        m_oldCallsign.clear();
    }

    void decode(const float* modem8k, int n, std::vector<float>& speech16k) override
    {
        reserve(m_rxOut, Api::rxRoom(n));
        const int got = Api::rx(m_handle.get(), modem8k, n, m_rxOut.data());
        speech16k.assign(m_rxOut.begin(), m_rxOut.begin() + got);
        if constexpr (Api::kResetKeepsCallsign) {
            m_syncSinceReset = m_syncSinceReset || libraryStatus().sync != 0;
        }
        if constexpr (Api::kOldCallsignReturns) {
            // Each callsign read is an event too: one read as the over ends
            // counts, also when it is the same as before.
            bool read = false;
            pace_event event;
            while (pace_modem_event(m_handle.get(), &event) != 0) {
                read = read || event.call[0] != '\0';
            }
            const typename Api::Status now = libraryStatus();
            if (now.sync != 0 && now.callsign[0] == '\0') {
                m_oldCallsign = m_lastCallsign;
            } else if (read || m_oldCallsign != now.callsign) {
                m_oldCallsign.clear();
            }
            if (now.callsign[0] != '\0') {
                m_lastCallsign = QByteArray(now.callsign);
            }
        }
        if constexpr (Api::kKeepsCallsign) {
            const typename Api::Status now = libraryStatus();
            // A signal found again may be the next station, and the library
            // cannot tell: the callsign from before is not this over's.
            if (now.sync != 0 && !m_followed) {
                m_oldCallsign = m_lastCallsign;
            }
            m_followed = now.sync != 0;
            m_lastCallsign = QByteArray(now.callsign);
            if (m_lastCallsign != m_oldCallsign) {
                m_oldCallsign.clear();
            }
            m_samplesWithoutSync = now.sync != 0 ? 0 : m_samplesWithoutSync + n;
            if (m_samplesWithoutSync >= kForgetCallsignSamples8k) {
                m_samplesWithoutSync = kForgetCallsignSamples8k;  // no overflow
                if (now.callsign[0] != '\0') {
                    resetRx();
                }
            }
        }
    }

    VoiceStatus status() const override
    {
        const typename Api::Status now = libraryStatus();
        VoiceStatus out;
        out.sync = now.sync != 0;
        out.snrDb = now.snr_db;
        out.offsetHz = now.freq_offset;
        const bool old = !m_oldCallsign.isEmpty() && m_oldCallsign == now.callsign;
        if (!old && (!Api::kResetKeepsCallsign || m_syncSinceReset)) {
            out.callsign = QString::fromLatin1(now.callsign);
            out.grid = QString::fromLatin1(now.grid);
        }
        return out;
    }

private:
    struct Closer {
        void operator()(typename Api::Handle* handle) const { Api::close(handle); }
    };

    static void reserve(std::vector<float>& room, int samples)
    {
        if (room.size() < size_t(samples)) {
            room.resize(size_t(samples));
        }
    }

    typename Api::Status libraryStatus() const
    {
        typename Api::Status now{};
        Api::rxStatus(m_handle.get(), &now);
        return now;
    }

    std::unique_ptr<typename Api::Handle, Closer> m_handle;
    std::vector<float> m_txOut;
    std::vector<float> m_rxOut;
    int m_samplesWithoutSync{0};
    bool m_syncSinceReset{false};
    // kKeepsCallsign and kOldCallsignReturns: the last callsign the library
    // gave, and the one from before the over being followed, or the last one.
    bool m_followed{false};
    QByteArray m_lastCallsign;
    QByteArray m_oldCallsign;
};

template <typename Api>
std::unique_ptr<VoiceCodec> openLibrary(const QString& modelPath)
{
    typename Api::Handle* handle = Api::openModel(ModelPaths::fopenPath(modelPath).constData());
    if (handle == nullptr) {
        return nullptr;
    }
    return std::make_unique<LibraryCodec<Api>>(handle);
}

}  // namespace

VoiceCodec::~VoiceCodec() = default;

std::unique_ptr<VoiceCodec> VoiceCodec::open(DSPMode mode, const QString& modelPath)
{
    std::unique_ptr<VoiceCodec> codec;
    if (!modelPath.isEmpty()) {
        switch (mode) {
        case DSPMode::NORA2:    codec = openLibrary<Nora>(modelPath); break;
        case DSPMode::PACE:     codec = openLibrary<Pace>(modelPath); break;
        case DSPMode::MONDRIAN: codec = openLibrary<Mondrian>(modelPath); break;
        default: break;
        }
    }
    if (!codec) {
        qCWarning(lcVoiceCodec) << digitalVoiceDisplayName(mode)
                                << "did not open; model file:" << modelPath;
    }
    return codec;
}

}  // namespace NereusSDR
