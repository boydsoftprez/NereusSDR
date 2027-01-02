// tests/voice/two_receivers.cpp  (NereusSDR)
//
// Several receivers of the digital voice libraries at once, each on a thread
// of its own and each hearing an over with a different callsign (R-DV-02).
// tst_voice_two_receivers runs it. Plain C++, no Qt, so that the same file
// also builds by hand with ThreadSanitizer, from the repository's root:
//
//   for f in nora/nora2 pace/pace pace/net mondrian/mondrian; do
//     gcc -O1 -g -fsanitize=thread -std=c99 -c third_party/$f.c -o $(basename $f).o
//   done
//   g++ -O1 -g -fsanitize=thread -std=c++20 -DVOICE_TWO_RECEIVERS_MAIN
//       -Ithird_party/nora -Ithird_party/pace -Ithird_party/mondrian
//       tests/voice/two_receivers.cpp nora2.o pace.o net.o mondrian.o -o two_receivers
//   ./two_receivers .

#include "two_receivers.h"

#include "VoiceWav.h"

#include "mondrian.h"
#include "nora2.h"
#include "pace.h"

#include <algorithm>
#include <atomic>
#include <memory>
#include <set>
#include <thread>

namespace voicetest {

namespace {

constexpr int kSpeechChunk = 1920; // 120 ms at 16 kHz
constexpr int kAirChunk = 960;     // 120 ms at 8 kHz
constexpr int kAirRate = 8000;
// Room for what any of the three writes in one call.
constexpr int kTxRoom = std::max(kSpeechChunk / 2 + 1024, PACE_TX_MAX_OUT(kSpeechChunk));
constexpr int kTxEndRoom = std::max(6144, PACE_TX_END_MAX_OUT);
constexpr int kRxRoom = std::max({NORA2_RX_MAX_OUT(kAirChunk), PACE_RX_MAX_OUT(kAirChunk),
                                  MONDRIAN_RX_MAX_OUT(kAirChunk)});

// The same calls under one name for each library.
class Modem {
public:
    virtual ~Modem() = default;
    virtual bool isOpen() const = 0;
    virtual bool beginOver(const char* callsign) = 0;
    virtual int send(const float* speech, int n, float* air) = 0;
    virtual int endOver(float* air) = 0;
    virtual int receive(const float* air, int n, float* speech) = 0;
    virtual std::string callsign() const = 0;
};

class NoraModem : public Modem {
public:
    explicit NoraModem(const std::string& model) : m_modem(nora2_open(model.c_str()), &nora2_close) {}
    bool isOpen() const override { return m_modem != nullptr; }
    bool beginOver(const char* callsign) override
    {
        const bool ok = nora2_tx_set_id(m_modem.get(), callsign, "") == 0;
        nora2_tx_reset(m_modem.get());
        return ok;
    }
    int send(const float* speech, int n, float* air) override
    {
        return nora2_tx(m_modem.get(), speech, n, air);
    }
    int endOver(float* air) override { return nora2_tx_end(m_modem.get(), air); }
    int receive(const float* air, int n, float* speech) override
    {
        return nora2_rx(m_modem.get(), air, n, speech);
    }
    std::string callsign() const override
    {
        nora2_status_t status;
        nora2_rx_status(m_modem.get(), &status);
        return status.callsign;
    }

private:
    std::unique_ptr<nora2_t, void (*)(nora2_t*)> m_modem;
};

class PaceModem : public Modem {
public:
    explicit PaceModem(const std::string& model) : m_modem(pace_open(model.c_str()), &pace_close) {}
    bool isOpen() const override { return m_modem != nullptr; }
    bool beginOver(const char* callsign) override
    {
        const bool ok = pace_tx_set_id(m_modem.get(), callsign, "") == 0;
        pace_tx_reset(m_modem.get());
        return ok;
    }
    int send(const float* speech, int n, float* air) override
    {
        return pace_tx(m_modem.get(), speech, n, air);
    }
    int endOver(float* air) override { return pace_tx_end(m_modem.get(), air); }
    int receive(const float* air, int n, float* speech) override
    {
        return pace_rx(m_modem.get(), air, n, speech);
    }
    std::string callsign() const override
    {
        pace_status_t status;
        pace_rx_status(m_modem.get(), &status);
        return status.callsign;
    }

private:
    std::unique_ptr<pace_t, void (*)(pace_t*)> m_modem;
};

class MondrianModem : public Modem {
public:
    explicit MondrianModem(const std::string& model)
        : m_modem(mondrian_open(model.c_str()), &mondrian_close) {}
    bool isOpen() const override { return m_modem != nullptr; }
    bool beginOver(const char* callsign) override
    {
        const bool ok = mondrian_tx_set_id(m_modem.get(), callsign, "") == 0;
        mondrian_tx_reset(m_modem.get());
        return ok;
    }
    int send(const float* speech, int n, float* air) override
    {
        return mondrian_tx(m_modem.get(), speech, n, air);
    }
    int endOver(float* air) override { return mondrian_tx_end(m_modem.get(), air); }
    int receive(const float* air, int n, float* speech) override
    {
        return mondrian_rx(m_modem.get(), air, n, speech);
    }
    std::string callsign() const override
    {
        mondrian_status_t status;
        mondrian_rx_status(m_modem.get(), &status);
        return status.callsign;
    }

private:
    std::unique_ptr<mondrian_t, void (*)(mondrian_t*)> m_modem;
};

const char* nameOf(Library library)
{
    switch (library) {
    case Library::Nora:
        return "NORA V2";
    case Library::Pace:
        return "PACE V1";
    case Library::Mondrian:
        break;
    }
    return "MONDRIAN";
}

std::unique_ptr<Modem> openModem(const Files& files, Library library)
{
    std::unique_ptr<Modem> modem;
    switch (library) {
    case Library::Nora:
        modem = std::make_unique<NoraModem>(files.nora);
        break;
    case Library::Pace:
        modem = std::make_unique<PaceModem>(files.pace);
        break;
    case Library::Mondrian:
        modem = std::make_unique<MondrianModem>(files.mondrian);
        break;
    }
    if (!modem->isOpen()) {
        modem.reset();
    }
    return modem;
}

// The whole over as 8 kHz audio, with half a second of silence before it and
// two seconds after. Empty when it could not be made.
std::vector<float> makeOver(const Files& files, const Receiver& receiver,
                            const std::vector<float>& speech)
{
    const std::unique_ptr<Modem> modem = openModem(files, receiver.library);
    if (!modem || !modem->beginOver(receiver.callsign.c_str())) {
        return {};
    }
    std::vector<float> air(kAirRate / 2, 0.0f);
    std::vector<float> out(std::max(kTxRoom, kTxEndRoom));
    for (std::size_t at = 0; at < speech.size(); at += kSpeechChunk) {
        const int n = int(std::min<std::size_t>(kSpeechChunk, speech.size() - at));
        const int got = modem->send(speech.data() + at, n, out.data());
        air.insert(air.end(), out.begin(), out.begin() + got);
    }
    const int got = modem->endOver(out.data());
    air.insert(air.end(), out.begin(), out.begin() + got);
    air.insert(air.end(), 2 * kAirRate, 0.0f);
    return air;
}

struct Heard {
    bool opened{false};
    std::set<std::string> callsigns;
    long speechSamples{0};
};

void listen(const Files& files, Library library, const std::vector<float>& air,
            std::atomic<int>& waiting, Heard& heard)
{
    // Everything, opening the model too, happens beside the other receivers.
    --waiting;
    while (waiting.load() > 0) {
        std::this_thread::yield();
    }
    const std::unique_ptr<Modem> modem = openModem(files, library);
    if (!modem) {
        return;
    }
    heard.opened = true;
    std::vector<float> speech(kRxRoom);
    for (std::size_t at = 0; at < air.size(); at += kAirChunk) {
        const int n = int(std::min<std::size_t>(kAirChunk, air.size() - at));
        heard.speechSamples += modem->receive(air.data() + at, n, speech.data());
        const std::string callsign = modem->callsign();
        if (!callsign.empty()) {
            heard.callsigns.insert(callsign);
        }
    }
}

} // namespace

std::string receiveTogether(const Files& files, const std::vector<Receiver>& receivers)
{
    const std::vector<float> speech = readWav(files.speech, 16000);
    if (speech.empty()) {
        return "cannot read " + files.speech;
    }
    std::vector<std::vector<float>> overs;
    for (const Receiver& receiver : receivers) {
        overs.push_back(makeOver(files, receiver, speech));
        if (overs.back().empty()) {
            return std::string("cannot make an over with ") + nameOf(receiver.library);
        }
    }

    std::vector<Heard> heard(receivers.size());
    std::atomic<int> waiting{int(receivers.size())};
    std::vector<std::thread> threads;
    for (std::size_t i = 0; i < receivers.size(); ++i) {
        threads.emplace_back([&, i] {
            listen(files, receivers[i].library, overs[i], waiting, heard[i]);
        });
    }
    for (std::thread& thread : threads) {
        thread.join();
    }

    std::string wrong;
    for (std::size_t i = 0; i < receivers.size(); ++i) {
        const std::string who = std::string(nameOf(receivers[i].library)) + " receiver "
            + std::to_string(i + 1) + ", sent " + receivers[i].callsign + ": ";
        if (!heard[i].opened) {
            wrong += who + "the model did not open. ";
            continue;
        }
        if (heard[i].callsigns != std::set<std::string>{receivers[i].callsign}) {
            wrong += who + "heard";
            for (const std::string& callsign : heard[i].callsigns) {
                wrong += " " + callsign;
            }
            wrong += heard[i].callsigns.empty() ? " no callsign. " : ". ";
        }
        // At least half of the speech that was sent.
        if (heard[i].speechSamples < long(speech.size() / 2)) {
            wrong += who + "gave out " + std::to_string(heard[i].speechSamples) + " samples of "
                + std::to_string(speech.size()) + ". ";
        }
    }
    return wrong;
}

} // namespace voicetest

#ifdef VOICE_TWO_RECEIVERS_MAIN
int main(int argc, char** argv)
{
    using voicetest::Library;
    const std::string root = argc > 1 ? argv[1] : ".";
    const voicetest::Files files{root + "/third_party/nora/models/nora2.bin",
                                 root + "/third_party/pace/models/pace.bin",
                                 root + "/third_party/mondrian/models/mondrian.bin",
                                 root + "/tests/data/voice/pace/speech.wav"};
    const std::vector<std::vector<voicetest::Receiver>> rounds{
        {{Library::Mondrian, "W1AW"}, {Library::Mondrian, "K1JT"}},
        {{Library::Nora, "W1AW"}, {Library::Nora, "K1JT"}},
        {{Library::Pace, "W1AW"}, {Library::Pace, "K1JT"}},
        {{Library::Nora, "W1AW"}, {Library::Pace, "K1JT"}, {Library::Mondrian, "N4IP"}},
    };
    int failures = 0;
    for (const std::vector<voicetest::Receiver>& round : rounds) {
        const std::string wrong = voicetest::receiveTogether(files, round);
        std::printf("%s\n", wrong.empty() ? "PASS" : wrong.c_str());
        failures += wrong.empty() ? 0 : 1;
    }
    return failures;
}
#endif
