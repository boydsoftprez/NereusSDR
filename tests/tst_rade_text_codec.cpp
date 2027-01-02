// SPDX-License-Identifier: GPL-3.0-or-later
//
// no-port-check: NereusSDR-original test. The vectors it reads were
// written by freedv-backend's own code (scripts/gen-rade-text-vectors.sh).
//
// tst_rade_text_codec: a NereusSDR station and a FreeDV station read each
// other's RADE end-of-over callsigns.
//
//   encodeMatchesFreeDv   RadeTextCodec::generateTxString writes exactly
//                         the 180 EOO floats freedv-backend's
//                         rade_text_generate_tx_string writes, for plain,
//                         lower-case, slashed, punctuated, out-of-set,
//                         over-long and empty callsigns. A FreeDV station
//                         therefore receives what it would from FreeDV.
//   decodeMatchesFreeDv   RadeTextCodec::decodeRx accepts (with the same
//                         text) or rejects exactly the clean and noisy
//                         symbol sets freedv-backend's rade_text_rx accepts
//                         or rejects: NereusSDR reads a FreeDV station as
//                         FreeDV does.
//   roundTrip             every encode vector decodes to FreeDV's text.
//   shortInputRejected    fewer than 56 symbols is refused, not read past.
//   v2...                 the same for the callsign RADE V2 sends beside the
//                         voice: the symbols are FreeDV's, a noisy stream
//                         gives the same texts at the same symbols as FreeDV's
//                         own receiver, from any place in the text, and
//                         minutes of noise give none.
//
// Modification history (NereusSDR):
//   2026-09-28  J.J. Boyd / KG4VCF  RADE end-of-over callsigns. AI tooling:
//                 Anthropic Claude Code.
//   2027-01-01  J.J. Boyd / KG4VCF  RADE V2 callsigns. AI tooling: Anthropic
//                 Claude Code.

#include <QtTest/QtTest>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

#include "core/RadeTextCodec.h"
#include "data/rade_text/freedv_backend_v2_vectors.h"
#include "data/rade_text/freedv_backend_vectors.h"

using namespace NereusSDR;
using radetext::stream::StreamReceiver;
using radetext::stream::StreamTransmitter;

namespace {

constexpr int kSymbolsPerSecond = 25;

StreamTransmitter sending(const char* callsign)
{
    StreamTransmitter tx;
    tx.setText(callsign, static_cast<int>(std::strlen(callsign)));
    return tx;
}

// xorshift64* with a Box-Muller transform: the same noise everywhere.
struct Noise {
    uint64_t s;
    double uniform()
    {
        s ^= s >> 12;
        s ^= s << 25;
        s ^= s >> 27;
        return (static_cast<double>((s * 0x2545F4914F6CDD1Dull) >> 11) + 1.0) / 9007199254740992.0;
    }
    float next()
    {
        const double u1 = uniform();
        const double u2 = uniform();
        return static_cast<float>(std::sqrt(-2.0 * std::log(u1)) * std::cos(6.283185307179586 * u2));
    }
};

}  // namespace

class TestRadeTextCodec : public QObject {
    Q_OBJECT

private slots:
    void encodeMatchesFreeDv();
    void decodeMatchesFreeDv();
    void roundTrip();
    void shortInputRejected();
    void erasedSymbols();
    void v2SymbolsMatchFreeDv();
    void v2ReceiverMatchesFreeDv();
    void v2DecodesFromAnyPlace();
    void v2NoiseGivesNoCallsign();
    void v2ResetForgetsWhatWasHeard();
    void v2NewTextStartsAtItsFirstSymbol();
    void v2OnlyWholeCallsignsCount_data();
    void v2OnlyWholeCallsignsCount();
};

void TestRadeTextCodec::encodeMatchesFreeDv()
{
    for (const auto& v : RadeTextVectors::kEncode) {
        std::vector<float> syms(RadeTextVectors::kEooFloats, -9.0f);
        radetext::generateTxString(v.callsign, static_cast<int>(std::strlen(v.callsign)),
                                   syms.data(), RadeTextVectors::kEooFloats);
        for (int i = 0; i < RadeTextVectors::kEooFloats; ++i) {
            if (syms[static_cast<size_t>(i)] != v.syms[i]) {
                QFAIL(qPrintable(QStringLiteral("callsign \"%1\": float %2 is %3, FreeDV wrote %4")
                                     .arg(QString::fromLatin1(v.callsign))
                                     .arg(i)
                                     .arg(syms[static_cast<size_t>(i)])
                                     .arg(v.syms[i])));
            }
        }
    }
}

void TestRadeTextCodec::decodeMatchesFreeDv()
{
    int accepted = 0;
    int rejected = 0;
    for (const auto& v : RadeTextVectors::kDecode) {
        std::string text;
        const bool ok = radetext::decodeRx(v.syms, RadeTextVectors::kEooFloats / 2, &text);
        QVERIFY2(ok == v.decoded,
                 qPrintable(QStringLiteral("%1: NereusSDR %2, FreeDV %3")
                                .arg(QString::fromLatin1(v.label))
                                .arg(ok ? "accepted" : "rejected")
                                .arg(v.decoded ? "accepted" : "rejected")));
        if (ok) {
            QCOMPARE(QString::fromStdString(text), QString::fromLatin1(v.text));
            ++accepted;
        } else {
            ++rejected;
        }
    }
    // The vector set holds both outcomes, so this checks both directions.
    QVERIFY(accepted > 0);
    QVERIFY(rejected > 0);
}

void TestRadeTextCodec::roundTrip()
{
    for (const auto& v : RadeTextVectors::kEncode) {
        std::vector<float> syms(RadeTextVectors::kEooFloats, 0.0f);
        radetext::generateTxString(v.callsign, static_cast<int>(std::strlen(v.callsign)),
                                   syms.data(), RadeTextVectors::kEooFloats);
        std::string text;
        QVERIFY(radetext::decodeRx(syms.data(), RadeTextVectors::kEooFloats / 2, &text));
        // The same vector's clean decode (FreeDV's text for it).
        bool found = false;
        const std::string label = std::string("clean ") + v.callsign;
        for (const auto& d : RadeTextVectors::kDecode) {
            if (label == d.label) {
                QCOMPARE(QString::fromStdString(text), QString::fromLatin1(d.text));
                found = true;
            }
        }
        QVERIFY(found);
    }
}

void TestRadeTextCodec::shortInputRejected()
{
    std::vector<float> syms(RadeTextVectors::kEooFloats, 0.0f);
    radetext::generateTxString("KG4VCF", 6, syms.data(), RadeTextVectors::kEooFloats);
    std::string text;
    QVERIFY(!radetext::decodeRx(syms.data(), radetext::kLdpcTotalSizeBits / 2 - 1, &text));
    // Exactly 56 symbols (no filler) still decodes: upstream's noise
    // estimate then falls back to its floor.
    QVERIFY(radetext::decodeRx(syms.data(), radetext::kLdpcTotalSizeBits / 2, &text));
    QCOMPARE(QString::fromStdString(text), QStringLiteral("KG4VCF"));
}

void TestRadeTextCodec::erasedSymbols()
{
    std::vector<float> syms(RadeTextVectors::kEooFloats, 0.0f);
    std::string text;
    const int symbols = RadeTextVectors::kEooFloats / 2;
    QVERIFY(!radetext::decodeRx(syms.data(), symbols, &text));

    // Lose a complex symbol but retain the other 55 and the filler.
    for (float lost : {0.0f, std::numeric_limits<float>::quiet_NaN(),
                       std::numeric_limits<float>::infinity()}) {
        radetext::generateTxString("KG4VCF", 6, syms.data(), RadeTextVectors::kEooFloats);
        syms[0] = lost;
        syms[1] = 0.0f;
        syms.back() = lost;  // Damage a filler symbol used for the noise estimate too.
        QVERIFY(radetext::decodeRx(syms.data(), symbols, &text));
        QCOMPARE(QString::fromStdString(text), QStringLiteral("KG4VCF"));
    }
}

void TestRadeTextCodec::v2SymbolsMatchFreeDv()
{
    for (const auto& v : RadeV2TextVectors::kCodewords) {
        StreamTransmitter tx = sending(v.callsign);
        const QByteArray want(v.symbols);
        QByteArray once;
        QByteArray twice;
        for (qsizetype i = 0; i < want.size(); ++i) {
            once.append(tx.nextSymbol() < 0 ? '1' : '0');
        }
        for (qsizetype i = 0; i < want.size(); ++i) {
            twice.append(tx.nextSymbol() < 0 ? '1' : '0');
        }
        QCOMPARE(once, want);
        QCOMPARE(twice, want);  // it repeats with nothing between
    }
}

void TestRadeTextCodec::v2ReceiverMatchesFreeDv()
{
    int silent = 0;
    for (const auto& stream : RadeV2TextVectors::kStreams) {
        StreamReceiver rx;
        QStringList got;
        QStringList want;
        for (size_t i = 0; i < stream.symbols64.size(); ++i) {
            if (const char* text = rx.rxSymbol(static_cast<float>(stream.symbols64[i]) / 64.0f)) {
                got += QStringLiteral("%1 %2").arg(i).arg(QString::fromLatin1(text));
            }
        }
        for (const auto& d : stream.deliveries) {
            want += QStringLiteral("%1 %2").arg(d.at).arg(QString::fromLatin1(d.text));
            QCOMPARE(QString::fromLatin1(d.text), QString::fromLatin1(stream.callsign));
        }
        QVERIFY2(got == want, qPrintable(QStringLiteral("%1: %2, FreeDV %3")
                                             .arg(QString::fromLatin1(stream.label), got.join(u", "),
                                                  want.join(u", "))));
        silent += want.isEmpty() ? 1 : 0;
    }
    QCOMPARE(silent, 2);  // the two too weak for FreeDV
}

void TestRadeTextCodec::v2DecodesFromAnyPlace()
{
    for (int start = 0; start < 112; ++start) {
        StreamTransmitter tx = sending("KG4VCF");
        for (int i = 0; i < start; ++i) {
            tx.nextSymbol();
        }
        StreamReceiver rx;
        QString heard;
        int after = 0;
        // FreeDV's own tests allow its search 20 symbols past the first 112.
        while (heard.isEmpty() && after < 112 + 20) {
            ++after;
            if (const char* text = rx.rxSymbol(0.9f * tx.nextSymbol())) {
                heard = QString::fromLatin1(text);
            }
        }
        QVERIFY2(heard == QStringLiteral("KG4VCF"), qPrintable(QStringLiteral("from symbol %1: %2").arg(start).arg(heard)));
    }
    // Two blocks: at most one pass to reach the first, and one to hear both.
    for (int start = 0; start < 224; start += 7) {
        StreamTransmitter tx = sending("VE3/KG4VCF/P");
        for (int i = 0; i < start; ++i) {
            tx.nextSymbol();
        }
        StreamReceiver rx;
        QString heard;
        for (int i = 0; i < 2 * 224 && heard.isEmpty(); ++i) {
            if (const char* text = rx.rxSymbol(0.9f * tx.nextSymbol())) {
                heard = QString::fromLatin1(text);
            }
        }
        QCOMPARE(heard, QStringLiteral("VE3/KG4VCF/P"));
    }
}

void TestRadeTextCodec::v2NoiseGivesNoCallsign()
{
    // Five minutes of noise, at the levels a receiver with no signal gives.
    for (const float level : {0.3f, 1.0f}) {
        Noise noise{level > 0.5f ? 20270101ull : 4747ull};
        StreamReceiver rx;
        for (int i = 0; i < 150 * kSymbolsPerSecond; ++i) {
            const char* text = rx.rxSymbol(level * noise.next());
            QVERIFY2(text == nullptr, text);
        }
    }
    // FreeDV with its reporting off sends -1 throughout, and a symbol may be
    // missing or not a number.
    for (const float constant : {-1.0f, 1.0f, 0.0f, std::numeric_limits<float>::quiet_NaN()}) {
        StreamReceiver rx;
        for (int i = 0; i < 60 * kSymbolsPerSecond; ++i) {
            QVERIFY(rx.rxSymbol(constant) == nullptr);
        }
        StreamTransmitter tx = sending("K6AQ");
        bool heard = false;
        for (int i = 0; i < 6 * 112; ++i) {
            const char* text = rx.rxSymbol(tx.nextSymbol());
            heard = heard || (text && QString::fromLatin1(text) == QStringLiteral("K6AQ"));
        }
        QVERIFY(heard);
    }
}

void TestRadeTextCodec::v2ResetForgetsWhatWasHeard()
{
    // 60 symbols of one station, then another from its start. Nothing of the
    // first is used, so the second needs all of its 112.
    StreamReceiver rx;
    StreamTransmitter first = sending("W1AW");
    StreamTransmitter second = sending("K6AQ");
    for (int i = 0; i < 60; ++i) {
        QVERIFY(rx.rxSymbol(first.nextSymbol()) == nullptr);
    }
    rx.reset();
    for (int i = 0; i < 111; ++i) {
        QVERIFY(rx.rxSymbol(second.nextSymbol()) == nullptr);
    }
    const char* text = rx.rxSymbol(second.nextSymbol());
    QVERIFY(text != nullptr);
    QCOMPARE(QString::fromLatin1(text), QStringLiteral("K6AQ"));
}

void TestRadeTextCodec::v2NewTextStartsAtItsFirstSymbol()
{
    StreamTransmitter tx = sending("W1AW");
    for (int i = 0; i < 50; ++i) {
        tx.nextSymbol();
    }
    tx.setText("K6AQ", 4);
    StreamTransmitter fresh = sending("K6AQ");
    for (int i = 0; i < 150; ++i) {
        QCOMPARE(tx.nextSymbol(), fresh.nextSymbol());
    }
    tx.restart();
    fresh = sending("K6AQ");
    for (int i = 0; i < 150; ++i) {
        QCOMPARE(tx.nextSymbol(), fresh.nextSymbol());
    }
}

void TestRadeTextCodec::v2OnlyWholeCallsignsCount_data()
{
    QTest::addColumn<bool>("valid");
    for (const char* good : {"KG4VCF", "W1AW", "2E0ABC", "VE3/K1ABC", "K1ABC/P", "k6aq"}) {
        QTest::newRow(good) << true;
    }
    // The first is freedv-gui's own example.
    for (const char* bad : {"109HA2376", "", "KG4", "HELLO", "K1ABC/", "K1ABC\n", "K1 ABC", "A/B/K1ABC/P"}) {
        QTest::newRow(bad) << false;
    }
}

void TestRadeTextCodec::v2OnlyWholeCallsignsCount()
{
    QFETCH(bool, valid);
    QCOMPARE(radetext::stream::isValidCallsign(QString::fromLatin1(QTest::currentDataTag())), valid);
}

QTEST_GUILESS_MAIN(TestRadeTextCodec)
#include "tst_rade_text_codec.moc"
