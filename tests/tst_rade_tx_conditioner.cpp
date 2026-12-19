// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 J.J. Boyd (KG4VCF)
// no-port-check: NereusSDR-original streaming mic tests.
// Modification history (NereusSDR):
//   2026-12-17 — J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.

#include "core/RadeTxConditioner.h"

#include <QtTest>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <vector>

using NereusSDR::RadeTxConditioner;

namespace {
constexpr int kRate = RadeTxConditioner::kSampleRate;
constexpr int kDelay = RadeTxConditioner::kLookaheadSamples;

std::vector<float> tone(int seconds, float peak)
{
    std::vector<float> samples(seconds * kRate);
    for (int i = 0; i < seconds * kRate; ++i) {
        samples[i] = peak * float(std::sin(2 * std::numbers::pi * 1000 * i / kRate));
    }
    return samples;
}
} // namespace

class TestRadeTxConditioner : public QObject {
    Q_OBJECT
private slots:
    void bypassIsTransparent()
    {
        RadeTxConditioner mic;
        std::array<float, 4> pcm{-1.5f, 0.25f, 0.5f, 1.2f};
        const auto input = pcm;
        mic.process(pcm.data(), int(pcm.size()), false, false);
        QVERIFY(pcm == input);
    }

    void levelerConverges_data()
    {
        QTest::addColumn<float>("peak");
        QTest::newRow("louder") << 0.2f;
        QTest::newRow("quieter") << 0.042f;
    }

    void levelerConverges()
    {
        QFETCH(float, peak);
        RadeTxConditioner mic;
        auto pcm = tone(32, peak);
        mic.process(pcm.data(), int(pcm.size()), true, true);
        QVERIFY(std::abs(mic.loudnessLufs() + 26.0f) < 0.4f);
        QVERIFY(std::abs(mic.gainDb()) < 12.0f);
        QVERIFY(peak > 0.1f ? mic.gainDb() < -8.0f : mic.gainDb() > 3.0f);

        std::array<float, kRate> pause{};
        mic.process(pause.data(), int(pause.size()), true, true);
        const float held = mic.gainDb();
        pause.fill(0);
        mic.process(pause.data(), int(pause.size()), true, true);
        QCOMPARE(mic.gainDb(), held);
        QVERIFY(std::all_of(pause.begin(), pause.end(), [](float x) { return x == 0; }));
    }

    void limiterOnlyMeasuresLoudness()
    {
        RadeTxConditioner mic;
        auto pcm = tone(1, 0.1f);
        const auto original = pcm;
        mic.process(pcm.data(), int(pcm.size()), false, true);
        // A -20 dBFS 1 kHz sine measures about -23 LUFS in mono.
        QVERIFY(std::abs(mic.loudnessLufs() + 23.0f) < 0.1f);
        QCOMPARE(mic.gainDb(), 0.0f);
        QVERIFY(std::equal(pcm.begin() + kDelay, pcm.end(), original.begin()));
    }

    void lastPeakSurvivesDrainAndNeverLeaksToNextOver()
    {
        RadeTxConditioner mic;
        std::array<float, 64> packet{};
        packet.back() = -2.0f;
        mic.process(packet.data(), int(packet.size()), false, true);
        std::array<float, kDelay> tail{};
        mic.process(tail.data(), int(tail.size()), false, true);
        QVERIFY(std::all_of(tail.begin(), tail.end() - 1, [](float x) { return x == 0; }));
        QVERIFY(tail.back() < -0.85f && tail.back() > -0.91f);
        packet.back() = 1;
        mic.process(packet.data(), int(packet.size()), false, true);
        mic.reset();
        tail.fill(0);
        mic.process(tail.data(), int(tail.size()), false, true);
        QVERIFY(std::all_of(tail.begin(), tail.end(), [](float x) { return x == 0; }));
    }

    void arbitraryChunkingAndInvalidInput()
    {
        RadeTxConditioner mic;
        auto pcm = tone(2, 0.22f);
        pcm[478] = std::numeric_limits<float>::infinity();
        pcm[479] = std::numeric_limits<float>::quiet_NaN();
        pcm[2401] = 4.0f;
        auto whole = pcm;
        mic.process(whole.data(), int(whole.size()), true, true);
        mic.reset();
        for (int i = 0; i < int(pcm.size()); i += 64) {
            mic.process(pcm.data() + i, std::min(64, int(pcm.size()) - i), true, true);
        }
        QVERIFY(pcm == whole);
        QVERIFY(std::all_of(pcm.begin(), pcm.end(), [](float x) { return std::abs(x) <= 1; }));
        QVERIFY(std::isfinite(mic.loudnessLufs()) && mic.gainDb() < 0.0f);
    }
};

QTEST_APPLESS_MAIN(TestRadeTxConditioner)
#include "tst_rade_tx_conditioner.moc"
