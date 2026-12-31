// no-port-check: NereusSDR-original test for the Phase 3J-1 closeout
// Item 3 Q_INVOKABLE long-tail shims.  Each test invokes a shim via the
// same QMetaObject::invokeMethod path TciProtocol uses in production,
// then verifies the underlying model state (SliceModel Q_PROPERTY or
// RadioModel field) changed as expected.  The matrix test
// (tst_tci_matrix_runner) already exercises these against TestMockRadio
// Model; this file pins the production-side wiring.
//
// One test per category (14 categories) rather than one per shim --
// per the plan doc's verification policy at
// docs/architecture/2026-05-12-phase3j-1-loose-ends-plan.md Item 3.

#include <QtTest/QtTest>
#include "core/TciProtocol.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "core/WdspTypes.h"

using namespace NereusSDR;

class TestTciRadioModelShims : public QObject {
    Q_OBJECT

private:
    // Helper: build a RadioModel + one active slice, return both for tests
    // that need slice-level state checks.
    static SliceModel* setupOneSlice(RadioModel& model) {
        const int idx = model.addSlice();
        Q_UNUSED(idx);
        return model.activeSlice();
    }

private slots:
    void vfo_lock_roundtrips() {
        RadioModel m;
        SliceModel* slice = setupOneSlice(m);
        QVERIFY(slice);
        QMetaObject::invokeMethod(&m, "setVfoLock",
                                  Q_ARG(int, 0), Q_ARG(int, 0),
                                  Q_ARG(bool, true));
        QVERIFY(slice->locked());
        bool out = false;
        QMetaObject::invokeMethod(&m, "vfoLock",
                                  Q_RETURN_ARG(bool, out),
                                  Q_ARG(int, 0), Q_ARG(int, 0));
        QVERIFY(out);
    }

    void lock_alias_routes_to_same_state() {
        RadioModel m;
        SliceModel* slice = setupOneSlice(m);
        QVERIFY(slice);
        QMetaObject::invokeMethod(&m, "setLock",
                                  Q_ARG(int, 0), Q_ARG(bool, true));
        QVERIFY(slice->locked());
    }

    void global_mute_roundtrips() {
        RadioModel m;
        QMetaObject::invokeMethod(&m, "setGlobalMute", Q_ARG(bool, true));
        bool out = false;
        QMetaObject::invokeMethod(&m, "globalMute",
                                  Q_RETURN_ARG(bool, out));
        QVERIFY(out);
    }

    void rx_mute_routes_to_slice() {
        RadioModel m;
        SliceModel* slice = setupOneSlice(m);
        QVERIFY(slice);
        QMetaObject::invokeMethod(&m, "setRxMute",
                                  Q_ARG(int, 0), Q_ARG(bool, true));
        QVERIFY(slice->muted());
    }

    void set_filter_band_routes_both_cutoffs() {
        RadioModel m;
        SliceModel* slice = setupOneSlice(m);
        QVERIFY(slice);
        QMetaObject::invokeMethod(&m, "setFilterBand",
                                  Q_ARG(int, 0),
                                  Q_ARG(int, 200),
                                  Q_ARG(int, 2800));
        QCOMPARE(slice->filterLow(),  200);
        QCOMPARE(slice->filterHigh(), 2800);
    }

    // PR #279 review P4 (2026-05-22): RadioModel::setFilterBand must use
    // the atomic SliceModel::setFilter(low, high) so filterChanged emits
    // exactly once with the final pair.  The earlier split path called
    // setFilterLow then setFilterHigh sequentially, emitting two
    // filterChanged events: first (newLow, oldHigh) -- a stale combo --
    // and then (newLow, newHigh).  TCI clients tracking the broadcast
    // saw an intermediate rx_filter_band frame with the old high cutoff
    // before the final value.  Fix in 9ae5f135 routed through the atomic
    // setter; this test pins that behaviour.
    void set_filter_band_emits_filter_changed_once() {
        RadioModel m;
        SliceModel* slice = setupOneSlice(m);
        QVERIFY(slice);
        // Seed a known starting filter so the change is unambiguous.
        slice->setFilter(100, 3000);
        QCOMPARE(slice->filterLow(),  100);
        QCOMPARE(slice->filterHigh(), 3000);

        QSignalSpy spy(slice, &SliceModel::filterChanged);
        QVERIFY(spy.isValid());

        // Now invoke the TCI shim, which used to call setFilterLow then
        // setFilterHigh (two emits, intermediate stale combo).  Atomic
        // path emits exactly once.
        QMetaObject::invokeMethod(&m, "setFilterBand",
                                  Q_ARG(int, 0),
                                  Q_ARG(int, 400),
                                  Q_ARG(int, 2800));
        QCOMPARE(spy.count(), 1);
        QList<QVariant> args = spy.takeFirst();
        QCOMPARE(args.size(), 2);
        // Crucially: the SINGLE emit carries the FINAL low + FINAL high,
        // not (newLow, oldHigh) which was the stale-intermediate bug.
        QCOMPARE(args.at(0).toInt(), 400);
        QCOMPARE(args.at(1).toInt(), 2800);

        QCOMPARE(slice->filterLow(),  400);
        QCOMPARE(slice->filterHigh(), 2800);
    }

    void agc_mode_string_maps_to_enum() {
        RadioModel m;
        SliceModel* slice = setupOneSlice(m);
        QVERIFY(slice);
        QMetaObject::invokeMethod(&m, "setAgcMode",
                                  Q_ARG(int, 0),
                                  Q_ARG(QString, QStringLiteral("FAST")));
        QCOMPARE(slice->agcMode(), AGCMode::Fast);
        QString out;
        QMetaObject::invokeMethod(&m, "agcMode",
                                  Q_RETURN_ARG(QString, out),
                                  Q_ARG(int, 0));
        // Note: RadioModel::agcMode() returns the upper-case enum-style
        // token used internally; TciProtocol::tciAgcModeForWire() converts
        // to the Thetis wire token at emit time (see prod_agc_mode_wire_
        // token_thetis_faithful below).
        QCOMPARE(out, QStringLiteral("FAST"));
    }

    // PR #279 review P2 (2026-05-22): pin the wire-token conversion that
    // bridges RadioModel's internal enum-style strings ("MED"/"FAST"/...)
    // to Thetis's lowercase TCI wire tokens ("normal"/"fast"/...).
    // Without this conversion the init burst emitted frames like
    // "agc_mode:0,MED;" instead of "agc_mode:0,normal;", which real
    // clients reject.  Mirrors Thetis agcModeToTciMode at TCIServer.cs:
    // 2260-2279 [v2.10.3.15].
    void prod_agc_mode_wire_token_thetis_faithful() {
        // Direct enum -> wire mapping.
        QCOMPARE(TciProtocol::tciAgcModeForWire(QStringLiteral("OFF")),
                 QStringLiteral("off"));
        QCOMPARE(TciProtocol::tciAgcModeForWire(QStringLiteral("LONG")),
                 QStringLiteral("long"));
        QCOMPARE(TciProtocol::tciAgcModeForWire(QStringLiteral("SLOW")),
                 QStringLiteral("slow"));
        QCOMPARE(TciProtocol::tciAgcModeForWire(QStringLiteral("FAST")),
                 QStringLiteral("fast"));
        QCOMPARE(TciProtocol::tciAgcModeForWire(QStringLiteral("CUSTOM")),
                 QStringLiteral("custom"));
        // MED -> normal special mapping (the bug reported in review P2).
        QCOMPARE(TciProtocol::tciAgcModeForWire(QStringLiteral("MED")),
                 QStringLiteral("normal"));

        // Synonyms that tciModeToAgcMode normalises (TCIServer.cs:2280-
        // 2303 [v2.10.3.15]) -- round-trip safety so a client that sent
        // "medium" or "fixed" sees the canonical token come back.
        QCOMPARE(TciProtocol::tciAgcModeForWire(QStringLiteral("MEDIUM")),
                 QStringLiteral("normal"));
        QCOMPARE(TciProtocol::tciAgcModeForWire(QStringLiteral("NORMAL")),
                 QStringLiteral("normal"));
        QCOMPARE(TciProtocol::tciAgcModeForWire(QStringLiteral("FIXD")),
                 QStringLiteral("off"));
        QCOMPARE(TciProtocol::tciAgcModeForWire(QStringLiteral("FIXED")),
                 QStringLiteral("off"));

        // Defensive default: unknown enum strings fall to "normal", same
        // as Thetis's default branch.  Catches any future enum addition
        // that forgets to extend the helper.
        QCOMPARE(TciProtocol::tciAgcModeForWire(QStringLiteral("BOGUS")),
                 QStringLiteral("normal"));
        QCOMPARE(TciProtocol::tciAgcModeForWire(QString()),
                 QStringLiteral("normal"));

        // Production-shaped end-to-end: SliceModel enum -> RadioModel
        // shim -> wire helper.  Locks in the integration that the init
        // burst exercises on real-client connect.
        RadioModel m;
        SliceModel* slice = setupOneSlice(m);
        QVERIFY(slice);
        slice->setAgcMode(AGCMode::Med);
        QString modeStr;
        QMetaObject::invokeMethod(&m, "agcMode",
                                  Q_RETURN_ARG(QString, modeStr),
                                  Q_ARG(int, 0));
        QCOMPARE(modeStr, QStringLiteral("MED"));
        QCOMPARE(TciProtocol::tciAgcModeForWire(modeStr),
                 QStringLiteral("normal"));
    }

    void agc_gain_routes_to_agc_top() {
        // TCI agc_gain is Thetis's AGC-T, the ptbRF value: handleAgcGain
        // calls SetAgcT(rx + 1, gain) (TCIServer.cs:5011-5026), which sets
        // the RF property (console.cs:51816-51833); ptbRF runs -20..120
        // (console.designer.cs:3708-3709) [v2.10.3.15]. Here that is
        // SliceModel::rfGain, which RadioModel hands to SetRXAAGCTop. It is
        // not agcThreshold, the -160..+2 threshold point the shim used to
        // write. After Longpath f1d0c181 (Martin Fischer, OE5SOS).
        RadioModel m;
        SliceModel* slice = setupOneSlice(m);
        QVERIFY(slice);
        const int thresholdBefore = slice->agcThreshold();
        QMetaObject::invokeMethod(&m, "setAgcGain",
                                  Q_ARG(int, 0), Q_ARG(int, 42));
        QCOMPARE(slice->rfGain(), 42);
        QCOMPARE(slice->agcThreshold(), thresholdBefore);
        int back = -1;
        QMetaObject::invokeMethod(&m, "agcGain",
                                  Q_RETURN_ARG(int, back), Q_ARG(int, 0));
        QCOMPARE(back, 42);

        // Both ends of Thetis's range reach the model; the old 0..100
        // clamp on rfGain folded them.
        QMetaObject::invokeMethod(&m, "setAgcGain",
                                  Q_ARG(int, 0), Q_ARG(int, -20));
        QCOMPARE(slice->rfGain(), -20);
        QMetaObject::invokeMethod(&m, "setAgcGain",
                                  Q_ARG(int, 0), Q_ARG(int, 120));
        QCOMPARE(slice->rfGain(), 120);
        QMetaObject::invokeMethod(&m, "agcGain",
                                  Q_RETURN_ARG(int, back), Q_ARG(int, 0));
        QCOMPARE(back, 120);
    }

    void squelch_enable_and_level_route_to_slice() {
        RadioModel m;
        SliceModel* slice = setupOneSlice(m);
        QVERIFY(slice);
        QMetaObject::invokeMethod(&m, "setSqlEnable",
                                  Q_ARG(int, 0), Q_ARG(bool, true));
        QVERIFY(slice->ssqlEnabled());
        QMetaObject::invokeMethod(&m, "setSqlLevel",
                                  Q_ARG(int, 0), Q_ARG(int, -73));
        QCOMPARE(static_cast<int>(slice->ssqlThresh()), -73);
    }

    void rit_xit_route_to_active_slice() {
        RadioModel m;
        SliceModel* slice = setupOneSlice(m);
        QVERIFY(slice);
        QMetaObject::invokeMethod(&m, "setRitEnable", Q_ARG(bool, true));
        QMetaObject::invokeMethod(&m, "setRitOffset", Q_ARG(int, 150));
        QVERIFY(slice->ritEnabled());
        QCOMPARE(slice->ritHz(), 150);

        QMetaObject::invokeMethod(&m, "setXitEnable", Q_ARG(bool, true));
        QMetaObject::invokeMethod(&m, "setXitOffset", Q_ARG(int, -200));
        QVERIFY(slice->xitEnabled());
        QCOMPARE(slice->xitHz(), -200);
    }

    void rx_balance_routes_to_audio_pan() {
        RadioModel m;
        SliceModel* slice = setupOneSlice(m);
        QVERIFY(slice);
        QMetaObject::invokeMethod(&m, "setRxBalance",
                                  Q_ARG(int, 0), Q_ARG(int, 0),
                                  Q_ARG(double, 0.25));
        QCOMPARE(slice->audioPan(), 0.25);
    }

    void rx_nb_toggles_nb_mode() {
        RadioModel m;
        SliceModel* slice = setupOneSlice(m);
        QVERIFY(slice);
        QMetaObject::invokeMethod(&m, "setRxNb",
                                  Q_ARG(int, 0), Q_ARG(bool, true));
        QVERIFY(slice->nbMode() != NbMode::Off);
        bool out = false;
        QMetaObject::invokeMethod(&m, "rxNb",
                                  Q_RETURN_ARG(bool, out),
                                  Q_ARG(int, 0));
        QVERIFY(out);
    }

    void rx_nr_selects_slot() {
        RadioModel m;
        SliceModel* slice = setupOneSlice(m);
        QVERIFY(slice);
        // nrIndex=1 maps to NR2 (EMNR) per the shim's switch table.
        QMetaObject::invokeMethod(&m, "setRxNr",
                                  Q_ARG(int, 0), Q_ARG(bool, true),
                                  Q_ARG(int, 1));
        QCOMPARE(slice->activeNr(), NrSlot::NR2);
        int idx = -1;
        QMetaObject::invokeMethod(&m, "rxNrIndex",
                                  Q_RETURN_ARG(int, idx),
                                  Q_ARG(int, 0));
        QCOMPARE(idx, 1);
    }

    void af_linear_and_mon_linear_roundtrip() {
        // Thetis TCI volume range is 0..100 linear (NOT 0..32767).  From
        // TCIServer.cs:4273-4294 [v2.10.3.15] linearToDbVolume /
        // dbToLinearVolume:
        //   double dbMin = -60f;  double dbMax = 0;
        //   double linearMax = 100f;  double linearMin = 0;
        // The TciProtocol parser (src/core/TciProtocol.cpp:2769-2789)
        // converts the wire-format dB value to 0..100 linear via
        // tciDbToLinearVolume BEFORE calling setAfLinear, so values
        // arriving at this shim are always in 0..100.
        //
        // Earlier versions of this test (c78ac725, May 13) sent 16384 / 8192
        // because the AF/MON shims were decoupled no-op caches.  PR #278
        // review P1 #1 fix (9ae5f135) rewired the shims to forward to live
        // AudioEngine::setVolume / TransmitModel::setMonitorVolume so a
        // real TCI client write actually affects radio audio (parity with
        // Thetis handleVolume / handleMONVolume).  Both forwarders clamp
        // to [0..100], so the legacy 16384 / 8192 args saturate to 100 / 100
        // and the original test fails.
        //
        // PR #279 (this commit's history) restored the test by:
        //  - merging JJ's main-branch 38c54e51 fix that swapped the args
        //    to in-spec 50 / 25,
        //  - and extending coverage to also exercise the boundary (100)
        //    and the out-of-range clamp branches (16384 -> 100, -50 -> 0)
        //    so the clamp semantic itself is locked.
        RadioModel m;
        int out = 0;

        // In-range round-trip (50 = -30 dB equivalent, mid-slider).
        QMetaObject::invokeMethod(&m, "setAfLinear", Q_ARG(int, 50));
        QMetaObject::invokeMethod(&m, "afLinear",
                                  Q_RETURN_ARG(int, out));
        QCOMPARE(out, 50);

        // Boundary round-trip (full volume).
        QMetaObject::invokeMethod(&m, "setAfLinear", Q_ARG(int, 100));
        QMetaObject::invokeMethod(&m, "afLinear",
                                  Q_RETURN_ARG(int, out));
        QCOMPARE(out, 100);

        // Out-of-range positive clamps to 100 (matches Thetis
        // dbToLinearVolume Math.Min(linearMax, ...)).
        QMetaObject::invokeMethod(&m, "setAfLinear", Q_ARG(int, 16384));
        QMetaObject::invokeMethod(&m, "afLinear",
                                  Q_RETURN_ARG(int, out));
        QCOMPARE(out, 100);

        // Out-of-range negative clamps to 0 (matches Thetis
        // dbToLinearVolume Math.Max(linearMin, ...)).
        QMetaObject::invokeMethod(&m, "setAfLinear", Q_ARG(int, -50));
        QMetaObject::invokeMethod(&m, "afLinear",
                                  Q_RETURN_ARG(int, out));
        QCOMPARE(out, 0);

        // MON volume: same range + clamp semantics (TXAF mirrors AF).
        // 25 is JJ's low-end main-branch value (38c54e51) preserved here.
        QMetaObject::invokeMethod(&m, "setMonLinear", Q_ARG(int, 25));
        QMetaObject::invokeMethod(&m, "monLinear",
                                  Q_RETURN_ARG(int, out));
        QCOMPARE(out, 25);

        // MON in-range mid (75) + out-of-range clamp (8192 -> 100).
        QMetaObject::invokeMethod(&m, "setMonLinear", Q_ARG(int, 75));
        QMetaObject::invokeMethod(&m, "monLinear",
                                  Q_RETURN_ARG(int, out));
        QCOMPARE(out, 75);

        QMetaObject::invokeMethod(&m, "setMonLinear", Q_ARG(int, 8192));
        QMetaObject::invokeMethod(&m, "monLinear",
                                  Q_RETURN_ARG(int, out));
        QCOMPARE(out, 100);
    }

    void iq_sample_rate_roundtrips() {
        RadioModel m;
        QMetaObject::invokeMethod(&m, "setIqSampleRate", Q_ARG(int, 192000));
        int out = 0;
        QMetaObject::invokeMethod(&m, "iqSampleRate",
                                  Q_RETURN_ARG(int, out));
        QCOMPARE(out, 192000);
    }

    void audio_stream_config_caches_last_value() {
        RadioModel m;
        QMetaObject::invokeMethod(&m, "setAudioSampleRate", Q_ARG(int, 24000));
        QMetaObject::invokeMethod(&m, "setAudioStreamSamples", Q_ARG(int, 1024));
        QMetaObject::invokeMethod(&m, "setAudioStreamChannels", Q_ARG(int, 1));
        int sr = 0, samples = 0, channels = 0;
        QMetaObject::invokeMethod(&m, "audioSampleRate",
                                  Q_RETURN_ARG(int, sr));
        QMetaObject::invokeMethod(&m, "audioStreamSamples",
                                  Q_RETURN_ARG(int, samples));
        QMetaObject::invokeMethod(&m, "audioStreamChannels",
                                  Q_RETURN_ARG(int, channels));
        QCOMPARE(sr, 24000);
        QCOMPARE(samples, 1024);
        QCOMPARE(channels, 1);
    }

    // TCI has no token for a digital voice mode. RADE is reported by the
    // app's own name and cannot be chosen from TCI; NORA2, PACE and MONDRIAN
    // are the same.
    void prod_digital_voice_modes_report_as_rade_does() {
        RadioModel model;
        SliceModel* const slice = setupOneSlice(model);
        QVERIFY(slice != nullptr);
        TciProtocol tci(&model);
        for (const DSPMode mode : {DSPMode::RADE_U, DSPMode::NORA2, DSPMode::PACE,
                                   DSPMode::MONDRIAN}) {
            const QString name = SliceModel::modeName(mode);
            slice->setDspMode(mode);
            QCOMPARE(tci.handleCommand(QStringLiteral("modulation:0;")),
                     QStringLiteral("modulation:0,%1;").arg(name));
            slice->setDspMode(DSPMode::USB);
            tci.handleCommand(QStringLiteral("modulation:0,%1;").arg(name));
            QCOMPARE(slice->dspMode(), DSPMode::USB);
        }
    }

    // PR #279 review P1 (2026-05-22): real-client connect was receiving
    // muted volume / iq_samplerate:0 / non-canonical sample type because
    // the prod RadioModel m_tciAfLinear / m_tciMonLinear / m_tciIqSampleRate
    // / m_tciAudioStreamSampleType defaults didn't match the mock golden
    // capture (0/0/0/"Float32" vs 50/50/192000/"float32").  CI passed on
    // the mock but the bench bug only showed up on real clients.  This
    // test exercises the production RadioModel pre-connect to lock in
    // Thetis-faithful defaults.
    void prod_init_burst_defaults_match_thetis_wire_expectations() {
        // Fresh RadioModel, no connection, no slice setup.  This is the
        // exact state TciProtocol::buildInitialRadioStateLines sees the
        // first time a real client connects before any user state has
        // been touched.
        RadioModel m;

        // AF volume range: 0..100 (Thetis TCIServer.cs:4273-4294
        // [v2.10.3.15] linearMin/linearMax). AudioEngine m_masterVolume
        // defaults to 0.5f -> 50 linear, so afLinear() returns 50 in
        // practice.  Asserting > 0 catches any regression that drops
        // the AudioEngine fallback and returns the m_tciAfLinear stub.
        int afLin = -1;
        QMetaObject::invokeMethod(&m, "afLinear", Qt::DirectConnection,
                                  Q_RETURN_ARG(int, afLin));
        QVERIFY2(afLin > 0 && afLin <= 100,
            qPrintable(QString("afLinear=%1, expected (0,100]; "
                "0 emits muted volume:-60.0; on first connect")
                .arg(afLin)));

        // MON volume range identical (Thetis TXAF mirrors AF).
        // TransmitModel m_monitorVolume defaults to 0.5f -> 50 linear.
        int monLin = -1;
        QMetaObject::invokeMethod(&m, "monLinear", Qt::DirectConnection,
                                  Q_RETURN_ARG(int, monLin));
        QVERIFY2(monLin > 0 && monLin <= 100,
            qPrintable(QString("monLinear=%1, expected (0,100]; "
                "0 emits muted mon_volume:-60.0; on first connect")
                .arg(monLin)));

        // audioStreamSampleType wire format is lowercase per Thetis
        // (TCIServer.cs audio_stream sample-type tokens float32/int16/
        // int24/int32 are all lower-case in golden captures).  The
        // mock-driven init-burst tests pass an already-normalized
        // lowercase string; this assertion guarantees prod RadioModel
        // ships the same casing so real clients get the canonical
        // token on first connect.
        QString sampleType;
        QMetaObject::invokeMethod(&m, "audioStreamSampleType",
                                  Qt::DirectConnection,
                                  Q_RETURN_ARG(QString, sampleType));
        QVERIFY2(!sampleType.isEmpty(),
            "audioStreamSampleType empty on fresh RadioModel");
        QCOMPARE(sampleType, sampleType.toLower());

        // iqSampleRate: prefers the live connection rate, falls back to
        // m_tciIqSampleRate.  Pre-connect (no connection wired) it
        // returns the m_tciIqSampleRate stub.  192000 is the canonical
        // HPSDR P2 default (matches SampleRateCatalog::kDefaultSampleRate
        // and the mock golden capture).  0 would emit iq_samplerate:0;
        // which real clients reject.
        int iqRate = -1;
        QMetaObject::invokeMethod(&m, "iqSampleRate", Qt::DirectConnection,
                                  Q_RETURN_ARG(int, iqRate));
        QVERIFY2(iqRate > 0,
            qPrintable(QString("iqSampleRate=%1, expected > 0; "
                "0 emits iq_samplerate:0; which real TCI clients reject")
                .arg(iqRate)));
    }

    void stub_dsp_toggles_roundtrip() {
        RadioModel m;
        setupOneSlice(m);
        // setRxCtun is what is left on the per-slice stub backing storage
        // (m_tciStubRx*).  setRxEnable was removed: rx_enable now answers
        // from RX2 (receiver 1's slice) and MOX, as Thetis handleRXEnable
        // does.  Four shims have since moved off it
        // to real model state: setRxAnf in Phase 3F Sub-Epic J Task 10, then
        // setRxApf and setRxBin in chip task_c1e6fbad, then setRxNf onto
        // NotchModel::globalEnabled in TNF section 6.4.  Their coverage is
        // anf_routes_to_slice_anf_enabled, apf_routes_to_slice_apf_enabled and
        // bin_routes_to_slice_binaural_enabled below, plus
        // tst_notch_tci_rx_nf_enable for NF.  setRxNf is kept in this
        // round-trip because the echo contract still holds for it; round-trip
        // alone is exactly what never caught that the stubbed ones reached no
        // DSP, so assert the destination too, not just the echo.
        for (const QByteArray name :
             {"setRxNf", "setRxCtun"})
        {
            QMetaObject::invokeMethod(&m, name.constData(),
                                      Q_ARG(int, 0), Q_ARG(bool, true));
        }
        const QByteArray getters[] = {
            "rxNf", "rxCtun"
        };
        for (const QByteArray& g : getters) {
            bool out = false;
            QMetaObject::invokeMethod(&m, g.constData(),
                                      Q_RETURN_ARG(bool, out),
                                      Q_ARG(int, 0));
            QVERIFY2(out, g.constData());
        }
    }

    // Phase 3F Sub-Epic J Task 10: setRxAnf/rxAnf now route through
    // SliceModel::anfEnabled (added by Task 1) instead of the m_tciStubRxApf
    // stub array they used to alias.  This is the production-side companion
    // to tst_tci_dispatch_seam's dispatch-entry-point coverage for rx_volume;
    // ANF has a real rx_anf_enable set/query dispatch case already (unlike
    // rx_volume), so this shim is exercised directly here.
    void anf_routes_to_slice_anf_enabled() {
        RadioModel m;
        SliceModel* slice = setupOneSlice(m);
        QVERIFY(slice);
        QVERIFY(!slice->anfEnabled());  // Neutral default per SliceModel.h.

        QMetaObject::invokeMethod(&m, "setRxAnf",
                                  Q_ARG(int, 0), Q_ARG(bool, true));
        QVERIFY(slice->anfEnabled());

        bool out = false;
        QMetaObject::invokeMethod(&m, "rxAnf",
                                  Q_RETURN_ARG(bool, out),
                                  Q_ARG(int, 0));
        QVERIFY(out);

        QMetaObject::invokeMethod(&m, "setRxAnf",
                                  Q_ARG(int, 0), Q_ARG(bool, false));
        QVERIFY(!slice->anfEnabled());
    }

    // Regression guard for the exact bug this task fixed: before Task 10,
    // setRxAnf(rx, true) wrote m_tciStubRxApf[rx] -- the SAME array
    // setRxApf/rxApf read -- so toggling ANF via TCI silently flipped APF's
    // reported state too.  This test would fail on the pre-fix code (it sets
    // ANF on and asserts APF stayed off) and passes now that ANF is routed
    // to its own SliceModel::anfEnabled property.
    void anf_no_longer_aliases_apf() {
        RadioModel m;
        SliceModel* slice = setupOneSlice(m);
        QVERIFY(slice);

        bool apfBefore = true;  // poison value
        QMetaObject::invokeMethod(&m, "rxApf",
                                  Q_RETURN_ARG(bool, apfBefore),
                                  Q_ARG(int, 0));
        QVERIFY2(!apfBefore, "APF must default to off");

        QMetaObject::invokeMethod(&m, "setRxAnf",
                                  Q_ARG(int, 0), Q_ARG(bool, true));

        bool apfAfter = true;  // poison value
        QMetaObject::invokeMethod(&m, "rxApf",
                                  Q_RETURN_ARG(bool, apfAfter),
                                  Q_ARG(int, 0));
        QVERIFY2(!apfAfter,
                 "setRxAnf must not flip APF's stored state (pre-Task-10 "
                 "bug: both shims aliased the same m_tciStubRxApf array)");
    }

    // Phase 3F chip task_c1e6fbad: APF and BIN join ANF in routing to their
    // real SliceModel properties.  Both existed as Q_PROPERTYs wired to WDSP
    // (RadioModel.cpp connects apfEnabledChanged -> RxChannel::setApfEnabled
    // and binauralEnabledChanged -> RxChannel::setBinauralEnabled) while these
    // two shims still stored into m_tciStubRxApf / m_tciStubRxBin and read
    // straight back out, so a TCI client could set APF or BIN, be told it took
    // effect, and change nothing in the DSP chain.
    //
    // Upstream is per-receiver for both:
    //   handleRxBinEnable  TCIServer.cs:1854-1869 [v2.10.3.15]
    //       consoleThreadSafe.SetBin(rx + 1, enabled) / GetBin(rx + 1)
    //   handleRxApfEnable  TCIServer.cs:1870-1894 [v2.10.3.15]
    //       SetupForm.RX1APFEnable / RX2APFEnable
    void apf_routes_to_slice_apf_enabled() {
        RadioModel m;
        SliceModel* slice = setupOneSlice(m);
        QVERIFY(slice);
        QVERIFY(!slice->apfEnabled());  // Neutral default per SliceModel.h.

        QMetaObject::invokeMethod(&m, "setRxApf",
                                  Q_ARG(int, 0), Q_ARG(bool, true));
        QVERIFY2(slice->apfEnabled(),
            "setRxApf must reach SliceModel::apfEnabled, which is the property "
            "RadioModel wires to RxChannel::setApfEnabled");

        bool out = false;
        QMetaObject::invokeMethod(&m, "rxApf",
                                  Q_RETURN_ARG(bool, out),
                                  Q_ARG(int, 0));
        QVERIFY(out);

        QMetaObject::invokeMethod(&m, "setRxApf",
                                  Q_ARG(int, 0), Q_ARG(bool, false));
        QVERIFY(!slice->apfEnabled());
    }

    void bin_routes_to_slice_binaural_enabled() {
        RadioModel m;
        SliceModel* slice = setupOneSlice(m);
        QVERIFY(slice);
        QVERIFY(!slice->binauralEnabled());  // Neutral default.

        QMetaObject::invokeMethod(&m, "setRxBin",
                                  Q_ARG(int, 0), Q_ARG(bool, true));
        QVERIFY2(slice->binauralEnabled(),
            "setRxBin must reach SliceModel::binauralEnabled, which is the "
            "property RadioModel wires to RxChannel::setBinauralEnabled");

        bool out = false;
        QMetaObject::invokeMethod(&m, "rxBin",
                                  Q_RETURN_ARG(bool, out),
                                  Q_ARG(int, 0));
        QVERIFY(out);

        QMetaObject::invokeMethod(&m, "setRxBin",
                                  Q_ARG(int, 0), Q_ARG(bool, false));
        QVERIFY(!slice->binauralEnabled());
    }

    // The shim array was one-per-rx, so a fix that routed only the active
    // slice would still read correct here on a one-slice model.  Two slices,
    // and only the addressed one may move.
    void apf_and_bin_address_the_requested_slice() {
        RadioModel m;
        const int slice0Id = m.addSlice();
        const int slice1Id = m.addSlice();
        SliceModel* slice0 = m.sliceById(slice0Id);
        SliceModel* slice1 = m.sliceById(slice1Id);
        QVERIFY(slice0 && slice1 && slice0 != slice1);

        QMetaObject::invokeMethod(&m, "setRxApf",
                                  Q_ARG(int, slice1Id), Q_ARG(bool, true));
        QMetaObject::invokeMethod(&m, "setRxBin",
                                  Q_ARG(int, slice1Id), Q_ARG(bool, true));

        QVERIFY(slice1->apfEnabled());
        QVERIFY(slice1->binauralEnabled());
        QVERIFY2(!slice0->apfEnabled(),
            "APF on one receiver must not follow onto another");
        QVERIFY2(!slice0->binauralEnabled(),
            "BIN on one receiver must not follow onto another");
    }

    void calibration_getters_report_level_calibration() {
        RadioModel m;
        setupOneSlice(m);
        // The meter and display offsets are the level calibration's
        // (TCIServer.cs:1160-1176 [v2.10.3.15]); tst_level_calibration pins
        // their defaults and stored values.
        const QList<QPair<QByteArray, double>> expected = {
            {"calibrationMeter",     m.rxMeterCalOffsetDb()},
            {"calibrationDisplay",   m.rxDisplayCalOffsetDb()},
            // The XVTR, 6 m and TX display terms are not reported (0.0).
            {"calibrationXvtr",      0.0},
            {"calibrationSixMeter",  0.0},
            {"calibrationTxDisplay", 0.0},
        };
        for (const auto& [name, want] : expected) {
            double out = 12345.0;  // poison value to verify it gets overwritten
            QMetaObject::invokeMethod(&m, name.constData(),
                                      Q_RETURN_ARG(double, out),
                                      Q_ARG(int, 0));
            QCOMPARE(out, want);
        }
    }

    void out_of_range_slice_silently_no_ops() {
        RadioModel m;
        // No slice added yet; every shim should silently no-op or return
        // a sensible default.  Crash-test only -- no assertion needed
        // beyond "test process didn't segfault".
        QMetaObject::invokeMethod(&m, "setRxMute",
                                  Q_ARG(int, 99), Q_ARG(bool, true));
        QMetaObject::invokeMethod(&m, "setAgcGain",
                                  Q_ARG(int, 99), Q_ARG(int, 42));
        QMetaObject::invokeMethod(&m, "setFilterBand",
                                  Q_ARG(int, -1), Q_ARG(int, 100),
                                  Q_ARG(int, 2900));
        bool b = false;
        int  i = 99;
        QMetaObject::invokeMethod(&m, "rxMute",
                                  Q_RETURN_ARG(bool, b), Q_ARG(int, 99));
        QCOMPARE(b, false);
        QMetaObject::invokeMethod(&m, "agcGain",
                                  Q_RETURN_ARG(int, i), Q_ARG(int, 99));
        QCOMPARE(i, 0);
    }
};

QTEST_MAIN(TestTciRadioModelShims)
#include "tst_tci_radio_model_shims.moc"
