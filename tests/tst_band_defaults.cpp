// tst_band_defaults.cpp
//
// no-port-check: Test file references Thetis behavior in commentary only;
// no Thetis source is translated here. Thetis cites are in BandDefaults.cpp.
//
// Seed-table integrity tests for BandDefaults (#118).
// Frequencies sourced verbatim from Thetis Region 2 seeds:
//   clsBandStackManager.cs:2099-2176 [v2.10.3.13 @ 501e3f51]

#include <QtTest/QtTest>

#include <cmath>


#include "core/WdspTypes.h"
#include "models/Band.h"
#include "models/BandDefaults.h"

using namespace NereusSDR;

class TestBandDefaults : public QObject {
    Q_OBJECT

private slots:
    void every_ham_band_has_valid_seed() {
        for (Band b : { Band::Band160m, Band::Band80m, Band::Band60m,
                        Band::Band40m,  Band::Band30m, Band::Band20m,
                        Band::Band17m,  Band::Band15m, Band::Band12m,
                        Band::Band10m,  Band::Band6m,  Band::WWV,
                        Band::GEN }) {
            BandSeed s = BandDefaults::seedFor(b);
            QVERIFY2(s.valid, qPrintable(QStringLiteral("Band %1 must have a valid seed")
                                          .arg(bandLabel(b))));
            QCOMPARE(s.band, b);
            QVERIFY(s.frequencyHz > 0.0);
        }
    }

    void xvtr_seed_is_invalid() {
        BandSeed s = BandDefaults::seedFor(Band::XVTR);
        QVERIFY(!s.valid);
    }

    void seed_freq_lands_inside_its_own_band() {
        // Skips GEN (fallback band — any-freq maps to it) and WWV
        // (detected at discrete centers ± window, so the 10 MHz seed
        // lands in WWV, not a ham band).
        for (Band b : { Band::Band160m, Band::Band80m, Band::Band60m,
                        Band::Band40m,  Band::Band30m, Band::Band20m,
                        Band::Band17m,  Band::Band15m, Band::Band12m,
                        Band::Band10m,  Band::Band6m }) {
            BandSeed s = BandDefaults::seedFor(b);
            Band derived = bandFromFrequency(s.frequencyHz);
            QVERIFY2(derived == b,
                     qPrintable(QStringLiteral("Seed for %1 (%2 Hz) derives to %3")
                                  .arg(bandLabel(b))
                                  .arg(s.frequencyHz)
                                  .arg(bandLabel(derived))));
        }
    }

    void wwv_seed_maps_to_wwv() {
        BandSeed s = BandDefaults::seedFor(Band::WWV);
        QCOMPARE(bandFromFrequency(s.frequencyHz), Band::WWV);
    }

    void seeds_match_thetis_region2_values() {
        // Exact values from clsBandStackManager.cs:2104-2168 (first voice
        // entry per band, Thetis v2.10.3.13).
        struct Expected { Band band; double hz; DSPMode mode; };
        const Expected table[] = {
            { Band::Band160m, 1840000.0,  DSPMode::LSB },   // :2104
            { Band::Band80m,  3650000.0,  DSPMode::LSB },   // :2109
            { Band::Band60m,  5354000.0,  DSPMode::USB },   // :2114
            { Band::Band40m,  7152000.0,  DSPMode::LSB },   // :2120
            { Band::Band30m,  10107000.0, DSPMode::CWU },   // :2123 (CW only)
            { Band::Band20m,  14155000.0, DSPMode::USB },   // :2130
            { Band::Band17m,  18125000.0, DSPMode::USB },   // :2135
            { Band::Band15m,  21205000.0, DSPMode::USB },   // :2140
            { Band::Band12m,  24931000.0, DSPMode::USB },   // :2145
            { Band::Band10m,  28305000.0, DSPMode::USB },   // :2150
            { Band::Band6m,   50125000.0, DSPMode::USB },   // :2155
            { Band::WWV,      10000000.0, DSPMode::SAM },   // :2165
            { Band::GEN,      13845000.0, DSPMode::SAM },   // :2168
        };
        for (const Expected& e : table) {
            BandSeed s = BandDefaults::seedFor(e.band);
            QCOMPARE(s.frequencyHz, e.hz);
            QCOMPARE(s.mode, e.mode);
        }
    }

    // Container item parity Task 35 fix round 1 (2026-10-26): the SWL
    // bands, the band grid's GEN group, seed from the first entry of each
    // band in Thetis AddBandStackSWL (clsBandStackManager.cs:2246-2303
    // [v2.10.3.15]), all SAM, and land in their own band.
    void swl_seeds_match_thetis_and_land_in_their_band() {
        struct Expected { Band band; double hz; };
        const Expected table[] = {
            { Band::Band120m,  2400000.0 },   // :2246
            { Band::Band90m,   3300000.0 },   // :2250
            { Band::Band61m,   4700000.0 },   // :2254
            { Band::Band49m,   5600000.0 },   // :2258
            { Band::Band41m,   7310000.0 },   // :2266
            { Band::Band31m,   9100000.0 },   // :2271
            { Band::Band25m,  11700000.0 },   // :2279
            { Band::Band22m,  13600000.0 },   // :2283
            { Band::Band19m,  15200000.0 },   // :2287
            { Band::Band16m,  17500000.0 },   // :2291
            { Band::Band14m,  18900000.0 },   // :2295
            { Band::Band13m,  21500000.0 },   // :2299
            { Band::Band11m,  25700000.0 },   // :2303
        };
        for (const Expected& e : table) {
            const BandSeed s = BandDefaults::seedFor(e.band);
            QVERIFY(s.valid);
            QCOMPARE(s.band, e.band);
            QCOMPARE(s.frequencyHz, e.hz);
            QCOMPARE(s.mode, DSPMode::SAM);
            QCOMPARE(BandDefaults::bandGridBandFromFrequency(s.frequencyHz), e.band);
            // bandFromFrequency itself never names an SWL band.
            QCOMPARE(bandFromFrequency(s.frequencyHz), Band::GEN);
        }
        // Ham bands and WWV come first; outside every range is GEN.
        QCOMPARE(BandDefaults::bandGridBandFromFrequency(14100000.0), Band::Band20m);
        QCOMPARE(BandDefaults::bandGridBandFromFrequency(10000000.0), Band::WWV);
        QCOMPARE(BandDefaults::bandGridBandFromFrequency(1000000.0), Band::GEN);
        QCOMPARE(BandDefaults::bandGridBandFromFrequency(30000000.0), Band::GEN);
    }

    // The output pins' band: Thetis's US SWL rows (clsBandStackManager.cs:
    // 1360-1372 [v2.10.3.15]), the lower edge in and the upper edge out, and
    // every ham, WWV and general coverage frequency as bandFromFrequency.
    void the_output_pins_band_at_every_edge()
    {
        struct Edge { double mhz; Band band; };
        const Edge edges[] = {
            {1.799999, Band::GEN},       {1.8, Band::Band160m},
            {2.000001, Band::Band120m},  {2.5, Band::WWV},
            {2.999999, Band::Band120m},  {3.0, Band::Band90m},
            {4.0, Band::Band80m},        {4.099999, Band::Band90m},
            {4.1, Band::Band61m},        {5.0, Band::WWV},
            {5.059999, Band::Band61m},   {5.06, Band::Band49m},
            {5.35, Band::Band60m},       {6.999999, Band::Band49m},
            {7.0, Band::Band40m},        {7.300001, Band::Band41m},
            {8.999999, Band::Band41m},   {9.0, Band::Band31m},
            {10.0, Band::WWV},           {10.12, Band::Band30m},
            {11.599999, Band::Band31m},  {11.6, Band::Band25m},
            {13.569999, Band::Band25m},  {13.57, Band::Band22m},
            {13.869999, Band::Band22m},  {13.87, Band::Band19m},
            {14.2, Band::Band20m},       {16.999999, Band::Band19m},
            {17.0, Band::Band16m},       {17.999999, Band::Band16m},
            {18.0, Band::Band14m},       {18.1, Band::Band17m},
            {20.999999, Band::Band14m},  {21.0, Band::Band15m},
            {21.450001, Band::Band13m},  {24.99, Band::Band12m},
            {24.994, Band::Band13m},     {25.0, Band::WWV},
            {25.006, Band::Band11m},     {27.999999, Band::Band11m},
            {28.0, Band::Band10m},       {29.700001, Band::GEN},
            {35.0, Band::GEN},           {50.1, Band::Band6m},
            {144.2, Band::Band2m}};
        for (const Edge& e : edges) {
            const double hz = std::round(e.mhz * 1.0e6);   // whole hertz, as the VFO
            QVERIFY2(BandDefaults::outputPinBandFromFrequency(hz) == e.band,
                     qPrintable(QString::number(e.mhz, 'f', 6)));
        }
        for (double hz = 100000.0; hz < 60000000.0; hz += 7000.0) {
            const Band plain = bandFromFrequency(hz);
            if (plain != Band::GEN) {
                QCOMPARE(BandDefaults::outputPinBandFromFrequency(hz), plain);
            }
        }
    }
};

QTEST_MAIN(TestBandDefaults)
#include "tst_band_defaults.moc"
