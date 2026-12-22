// =================================================================
// src/core/codec/CodecContext.h  (NereusSDR)
// =================================================================
//
// POD aggregating the live state every IP1Codec subclass needs to
// produce a 5-byte C&C bank payload. Lifted from P1RadioConnection
// member variables to make codec subclasses pure functions of
// {ctx × bank} — trivially unit-testable without a live socket.
//
// NereusSDR-original. No Thetis port; no PROVENANCE row.
// Independently implemented from Protocol 1 interface design.
//
// no-port-check: NereusSDR-original aggregator. Field-level comments may
//   cite Thetis for default-value origins (e.g. create_rnet defaults from
//   netInterface.c:1416) without making the file a port.
//
// Modification history (NereusSDR):
//   2026-12-22 - xvtrEnable and txOnTransverter: transmit through a
//                transverter. J.J. Boyd (KG4VCF), AI-assisted via Claude
//                Code.
//   2026-12-22 - SliceConfig::adc and onRx2Jack replace antennaIndex: the
//                jack table gives a stream's ADC. p1AdcCntrlOverridden.
//                J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-11-06 - ddcIndexLimit: the first DDC the radio does not have
//                (J.J. Boyd KG4VCF, AI-assisted: Claude Code).
//   2026-10-26 - ocExtrasByte and kDxWireMask: the Anvelina PRO3 DX open
//                collector outputs (J.J. Boyd KG4VCF, AI-assisted: Claude
//                Code).
//   2026-10-26 - bpf2GndOnTx: "Gnd BPF2 on Tx", P2 Alex1 bit 8 while keyed
//                (J.J. Boyd KG4VCF, AI-assisted: Claude Code).
//   2026-10-26: CW transmit, the CW wire state the P1 codecs read (cw) and
//               the P2 CW edge length 9. J.J. Boyd (KG4VCF), AI-assisted
//               via Claude Code.
// =================================================================

#pragma once

#include <QtGlobal>
#include <QMetaType>
#include <cstdint>

#include "../HpsdrModel.h"
#include "CwWireState.h"

namespace NereusSDR {

/// The bits of the Anvelina DX byte (ocExtrasByte) that reach the wire:
/// bits 1-4, USEROUT7 .. USEROUT10.
///
/// NereusSDR-divergence (JJ, 2026-10-26): Thetis masks the byte with 0x0f,
///   From Thetis ChannelMaster/network.c:1019 [v2.10.3.15]
///   From Thetis-Enhanced (EU2AV) ChannelMaster/network.c:1019 [@567a7ec]
///     packetbuf[1397] = prn->oc_output_extras & 0x0f;  // [4:0]
///   From Thetis ChannelMaster/networkproto1.c:670 [v2.10.3.15]
///   From Thetis-Enhanced (EU2AV) ChannelMaster/networkproto1.c:670 [@567a7ec]
///     C1 = prn->oc_output_extras & 0x0f;  // [4:0]
/// which never sends bit 4 although its own comment reads "[4:0]", so
/// USEROUT10 could not be switched. NereusSDR follows the spec and the
/// gateware so all four outputs work:
///   Spec: Open_Collector_Anvelina_DX for Thetis (EU2AV, 2026-05-21),
///   page 2, "Structure of Byte 1397": bit 1 -> USEROUT7 .. bit 4 ->
///   USEROUT10, bit 0 reserved (always 0), bits 7:5 transmitted as 0.
///   Gateware n1gp-Anvelina_PROIII Orion.v:923 [@8e86a61]:
///     assign USEROUT10 = run ? Open_Collector_Anvelina_DX[4] : 1'b0;
inline constexpr quint8 kDxWireMask = 0x1E;

/// Operator-driven configuration that the codec consumes to produce a
/// DdcAssignment. Phase 3F Sub-Epic B Task 1.
///
/// Phase 3F Sub-Epic I Task 7b: `applyDdcAssignment` takes an array of these
/// indexed by DDC STREAM (up to 5 on 2-ADC boards), not by slice. A stream is
/// one hardware DDC; slices bind to streams many-to-one, so `frequencyHz` is
/// the stream's window CENTRE (slices sit at shift offsets inside it) and
/// `txBound` / `diversityRequested` are the OR across the slices sharing it.
/// The struct name predates the stream model and is kept to bound the rename's
/// blast radius. The single-slice-per-stream case is unchanged.
///
/// Design: docs/architecture/2026-05-26-phase3f-sub-epic-b-codec-chain-plan.md §Task 1.
struct SliceConfig {
    qint64 frequencyHz {0};            ///< slice's current freq
    int    bandIndex {-1};             ///< 0..13 for HF bands + WWV/GEN/XVTR, see Band enum
    int    sampleRateHz {192000};      ///< per-slice DDC rate (SampleRateCatalog::kDefaultSampleRate default)
    int    adc {0};                    ///< ADC that hears the stream's receive jack (jackRoute, RxJack.h)
    bool   onRx2Jack {false};          ///< the stream is on RxJack::Rx2; the only jack Protocol 1 moves a slot for
    bool   txBound {false};            ///< only one slice is txBound at any moment
    bool   diversityRequested {false}; ///< this stream hosts the requested Diversity owner
    bool   live {false};               ///< false = dormant placeholder, codec skips
};

struct CodecContext {
    // The first DDC index the radio does not have, 0 for no limit
    // (BoardCapsTable::ddcIndexLimit). P2CodecOrionMkII::applyDdcAssignment
    // reads it; RadioModel::currentCodecContext sets it.
    int ddcIndexLimit{0};

    // NereusSDR-original: logical target stream, independent of physical pair
    // DDC0/1 and of the one process-wide WDSP External Diversity id.
    int diversityStream{0};
    // ADC supply voltage in volts (33 or 50).
    // From Thetis cmaster.SetADCSupply(0, N) — clsHardwareSpecific.cs:85-191 [v2.10.3.15].
    //
    // B3 WIRE FORMAT AUDIT (2026-05-22):
    // SetADCSupply is a DLL P/Invoke into ChannelMaster.dll, defined at
    // txgain.c:164 [v2.10.3.15]:
    //   PORT void SetADCSupply(int txid, int v) { a->adc_supply = v; }
    // It stores the value in a txgain DSP struct consumed by xtxgain() at
    // txgain.c:90-100 for PA over-drive protection scaling:
    //   case 33: ptn = 1/10^(adc_value/2730.0)
    //   case 50: ptn = 1/10^(adc_value/1802.0)
    // This is a WDSP-internal value — it does NOT encode into any P1 C&C byte
    // or P2 command frame. No occurrence found in network.c, networkproto1.c,
    // netInterface.c, or any frame-compose path.
    // Hermes-family boards: 33 V. OrionMKII/Saturn-family: 50 V.
    // 0 = sentinel "not set / use WDSP default". Populated by buildCodecContext()
    // from HardwareProfile::adcSupplyVoltage; WDSP will be called at connect
    // time when WdspEngine::setADCSupply() is added (planned post-B5).
    int     adcSupplyVoltage{0};

    // L/R audio channel swap flag.
    // From Thetis NetworkIO.LRAudioSwap(N) — clsHardwareSpecific.cs:85-191 [v2.10.3.15].
    //
    // B3 WIRE FORMAT AUDIT (2026-05-22):
    // LRAudioSwap is a DLL P/Invoke into ChannelMaster.dll
    // (NetworkIOImports.cs:375 [v2.10.3.15]), defined at netInterface.c:1409:
    //   void LRAudioSwap(int swap) { if (prn->lr_audio_swap != swap) prn->lr_audio_swap = swap; }
    // The flag is consumed in sendOutbound() at network.c:1277 (Protocol 2 only,
    // inside `if (RadioProtocol == ETH)` block):
    //   if (prn->lr_audio_swap) { swap out[i+0] ↔ out[i+1] for each stereo pair }
    // This swaps the L/R sample ORDER in the outbound audio stream — it is NOT
    // a bit in any C&C bank byte or P2 command frame.
    // True for Hermes-family boards (HERMES/ANAN10/ANAN10E/ANAN100/ANAN100B);
    // false for all modern boards (Angelia/Orion/OrionMKII/Saturn/HermesC10).
    // Populated by buildCodecContext() from HardwareProfile::lrAudioSwap;
    // forwarded to WDSP audio path (not a frame byte — B4 as planned cannot
    // be implemented; WDSP integration is the correct path).
    bool    lrAudioSwap{false};

    // MOX (transmit) bit — OR'd into low bit of C0.
    bool    mox{false};

    // RX-side step attenuator per ADC, 0-63 dB (clamped per board).
    int     rxStepAttn[3]{};

    // TX-side step attenuator per ADC. HL2 sends txStepAttn[0] when MOX=1
    // (mi0bot networkproto1.c:1099-1102).
    int     txStepAttn[3]{};

    // Per-RX preamp enable bits.
    bool    rxPreamp[3]{};

    // Per-ADC dither + random bits — default ON to match
    // P1RadioConnection legacy state (m_dither[3]{true,true,true},
    // m_random[3]{true,true,true}). Bank 0 C3 bits 3 + 4.
    bool    dither[3]{true, true, true};
    bool    random[3]{true, true, true};

    // ── P2-specific fields ──────────────────────────────────────────────
    //
    // Saturn BPF1 band-edge override bits — populated by
    // P2RadioConnection::setReceiverFrequency when the connected board
    // is ANAN-G2 / G2-1K AND user has configured Saturn BPF1 edges
    // distinct from Alex defaults (see Phase 3P-B spec §7.1, Phase F
    // mockup page-alex1-filters.html). When 0, P2CodecSaturn falls back
    // to Alex bits computed by AlexFilterMap.
    quint8  p2SaturnBpfHpfBits{0};
    quint8  p2SaturnBpfLpfBits{0};

    // Per-receiver antenna routing (RX1/RX2/RX3). Phase F antenna
    // assignment populates these from the per-band Alex matrix; Phase B
    // codecs read them but the Antenna Control sub-sub-tab UI lands in
    // Phase F.
    int     p2RxAnt[3]{0, 0, 0};

    // Per-ADC RX1 preamp toggle (OrionMKII-family + Saturn-family
    // dual-ADC boards). Phase B Task 10 wires the RxApplet UI for this;
    // P2CodecOrionMkII reads it for byte 1403 bit 1 in CmdHighPriority.
    bool    p2Rx1Preamp{false};

    // The speaker amplifier mute, high-priority byte 1400 bit 1 (R-SPK-09).
    // P2RadioConnection::buildCodecContext sets it from speakerAmplifierOff
    // (SpeakerAmplifier.h); false on every model without the amplifier.
    bool    p2SpeakerAmpOff{false};

    // Alex HPF / LPF bits — recomputed by P1RadioConnection on freq change
    // via AlexFilterMap. Codec only emits them.
    //
    // alexHpfBits is the ADC0 / Alex0 chain. Phase 3F: when a slice set is
    // live it carries AlexController's per-ADC decision for ADC0 rather than
    // the last-retuned receiver's frequency.
    quint8  alexHpfBits{0};

    // alexLpfBits is the Alex0 word's low-pass. Alex0's LPF is a RECEIVE
    // selection while the radio is receiving, and the TRANSMIT selection
    // while it is transmitting, because on older hardware Alex0's LPF is
    // the one physically in the TX path.
    //   From Thetis ChannelMaster/netInterface.c:682-726 [v2.10.3.15]
    //     if (isMox || !isTX)  -> write Alex0 (AlexLPFMask)
    quint8  alexLpfBits{0};

    // alexLpfBitsTx is the Alex1 word's low-pass — the TX low-pass proper.
    // It is ALWAYS derived from the transmit frequency and must never take a
    // receive frequency: on a multi-slice radio a receive retune onto a low
    // band would otherwise leave the transmitter keying into a low-pass far
    // below its own carrier.
    //   From Thetis ChannelMaster/netInterface.c:682-726 [v2.10.3.15]
    //     if (isMox || isTX)   -> write Alex1 (Alex1LPFMask)
    //   From Thetis console.cs:15464-15468 UpdateTXDDSFreq [v2.10.3.15]
    //     setAlexLPF(tx_dds_freq_mhz, true);   // the only isTX=true caller
    // Upstream inline attribution preserved verbatim (console.cs:15471):
    //   if (MOX)//[2.10.3.13]MW0LGE
    //   Upstream comment preserved verbatim (netInterface.c:676-680):
    //     // LPF bits can be used in older radioas as part of RX filtering too.
    //     // Change to protocol 2 from 4.3 onwards: TX settings are encoded in
    //     // the Alex1 word to remain comparible with older hardware, the logic
    //     // will be:
    //     // if MOX, write settings to alex0 and alex1
    //     // if not MOX, write to alex1 if a TX setting else write to alex0
    quint8  alexLpfBitsTx{0};

    // Alex1 / ADC1 chain HPF bits — Phase 3F.
    //
    // Thetis writes two independent Alex words, prbpfilter (Alex0, fed from
    // setAlex1HPF(_rx1_dds_freq)) and prbpfilter2 (Alex1, fed from
    // setAlex2HPF(rx2_dds_freq_mhz)).
    //   From Thetis console.cs:15401 + 15435-15443 [v2.10.3.15]
    //[2.10.3.13]MW0LGE
    //   From Thetis ChannelMaster/netInterface.c:604-651 [v2.10.3.15]
    //   Upstream inline attribution preserved verbatim (console.cs:15441):
    //     HardwareSpecific.Model == HPSDRModel.REDPITAYA) //DH1KLM
    //
    // -1 means "no decision": nothing is receiving on ADC1, so buildAlex1
    // keeps its pre-Phase-3F encoding (Alex0's bits mirrored across with the
    // bypass bit masked off). Thetis reaches the same place from the other
    // direction: setAlex2HPF is only called when RX2 exists, so on a radio
    // with one receiver prbpfilter2's HPF nibble is simply never written.
    int     alexHpfBitsAdc1{-1};

    // P2 run state — prn->run. Set by P2RadioConnection on start/stop.
    bool    p2Running{false};

    // P2 PTT out + CW keying bits — prn->tx[0].ptt_out / cwx / dot / dash.
    // Mapped to CmdHighPriority byte 4 (PTT/run) and byte 5 (CW bits).
    int     p2PttOut{0};
    int     p2Cwx{0};
    int     p2Dot{0};
    int     p2Dash{0};

    // P2 PureSignal run flag — prn->puresignal_run.  When this AND
    // p2PttOut are both true, CmdHighPriority bytes 9-16 (DDC0 + DDC1
    // frequencies) are overridden to TX freq instead of RX freqs, so
    // both DDCs sample at the TX frequency for PA-feedback / TX-monitor
    // capture.  From Thetis network.c:936-945 [v2.10.3.13]:
    //   packetbuf[9..12] = (prn->tx[0].ptt_out && prn->puresignal_run)
    //                      ? tx_freq_phase_word : rx0_freq_phase_word;
    //   packetbuf[13..16] = same gate, rx1 freq fallback.
    bool    puresignalRun{false};

    // P2 TX drive level — prn->tx[0].drive_level. Byte 345 of CmdHighPriority.
    int     p2DriveLevel{0};

    // P2 TX PA enable — prn->tx[0].pa. Byte 58 of CmdGeneral (inverted).
    // Default 1 = PA enabled → byte 58 = 0 ((!pa) & 0x01).
    int     p2TxPa{1};

    // P2 TX phase shift — prn->tx[0].phase_shift. Bytes 26-27 of CmdTx.
    int     p2TxPhaseShift{0};

    // P2 TX sampling rate — prn->tx[0].sampling_rate (kHz). Bytes 14-15 CmdTx.
    // Default 192 per Thetis create_rnet (netInterface.c:1513).
    int     p2TxSamplingRate{192};

    // P2 number of ADCs / DACs — prn->num_adc / num_dac. Byte 4 of CmdRx/CmdTx.
    int     p2NumAdc{1};
    int     p2NumDac{1};

    // P2 RX per-DDC state (up to 7 DDCs). Mapped from m_rx[] in composeCmdRx.
    // p2RxEnable: enable bit per DDC.  p2RxAdc: ADC assignment.
    // p2RxSamplingRate: rate in kHz. p2RxBitDepth: bit depth (24 default).
    int     p2RxEnable[7]{0, 0, 0, 0, 0, 0, 0};
    int     p2RxAdcAssign[7]{0, 0, 0, 0, 0, 0, 0};
    int     p2RxSamplingRate[7]{48, 48, 48, 48, 48, 48, 48};
    int     p2RxBitDepth[7]{24, 24, 24, 24, 24, 24, 24};
    int     p2RxSync{0};  // prn->rx[0].sync — byte 1363 of CmdRx

    // P2 custom port base — prn->p2_custom_port_base. Default 1025.
    int     p2CustomPortBase{1025};

    // P2 wideband settings — prn->wb_samples_per_packet / wb_sample_size /
    // wb_update_rate / wb_packets_per_frame. From Thetis create_rnet defaults.
    int     p2WbSamplesPerPacket{512};
    int     p2WbSampleSize{16};
    int     p2WbUpdateRate{70};
    int     p2WbPacketsPerFrame{32};

    // Phase 3F Sub-Epic F Task 1: P2 wideband per-ADC enable mask.
    // Bit N corresponds to ADCN. From Thetis network.c:879 [v2.10.3.15]:
    //   packetbuf[23] = (char)_InterlockedAnd(&prn->wb_enable, 0xff);
    // Populated by buildCodecContext() from
    // P2RadioConnection::wbEnableMask(); P2CodecOrionMkII::composeCmdGeneral
    // emits it to buf[23]. Default 0 preserves pre-Phase-3F wire behaviour
    // (no wideband streams active).
    quint8  p2WbEnableMask{0};

    // P2 watchdog timer — prn->wdt. 0 = disabled. Byte 38 of CmdGeneral.
    int     p2Wdt{0};

    // P2 CW state — prn->cw.*. Used in CmdTx bytes 5-13, 17.
    unsigned char p2CwModeControl{0};
    int     p2CwSidetoneLevel{0};
    int     p2CwSidetoneFreq{0};
    int     p2CwKeyerSpeed{0};
    int     p2CwKeyerWeight{0};
    int     p2CwHangDelay{0};
    int     p2CwRfDelay{0};
    // Edge length 9: Thetis's create_rnet seeds 7 (netInterface.c:1454), and
    // Setup then sends 9 at all times.
    // From Thetis setup.cs:29327 [v2.10.3.15]
    //   // for DL1YCF CW Edge
    //   NetworkIO.SetCWEdgeLength(9);
    int     p2CwEdgeLength{9};

    // P2 Mic state — prn->mic.*. Used in CmdTx bytes 50-51.
    unsigned char p2MicControl{0};
    int     p2MicLineInGain{0};

    // P2 Alex antenna selection — rxAnt/txAnt for Alex0/Alex1 register.
    // 1=ANT1, 2=ANT2, 3=ANT3. Default 1.
    int     p2AlexRxAnt{1};
    int     p2AlexTxAnt{1};

    // TX drive level (0-255).
    int     txDrive{0};

    // PA enable — still used for HPF/LPF routing and meter scaling logic.
    // NOTE: paEnabled no longer controls bank-10 C3 bit 7 on the wire;
    // that bit is now driven by trxRelay (see below).  Retain paEnabled
    // for any caller that needs the PA-profile flag independently.
    bool    paEnabled{false};

    // Alex T/R relay engage state (bank 10 C3 bit 7, INVERTED on the wire).
    // true  = relay engaged (normal TX path) → bit 7 = 0
    // false = relay disabled (PA bypass / RX protect) → bit 7 = 1
    // Source: deskhpsdr/src/old_protocol.c:2909-2910 [@120188f]
    //   if (txband->disablePA || !pa_enabled)
    //       output_buffer[C3] |= 0x80; // disable Alex T/R relay
    // Populated by buildCodecContext() from P1RadioConnection::m_trxRelay.
    bool    trxRelay{false};

    // "Disable HF PA" (RadioConnection::setPaDisabled) or a transverter that
    // leaves the PA off (radioPaDisabled), Thetis prn->tx[0].pa = 1. P1: bank 10 C3 bit 7 set, and on the HL2 bank 10 C2 bit 3 clear.
    // P2: the Alex T/R relay (Alex0 bits 27 and 18, Alex1 bit 18) left open
    // while keyed. P2's CmdGeneral byte 58 reads p2TxPa, which the P2
    // connection sets from the same flag.
    // From Thetis ChannelMaster/networkproto1.c:583-586 [v2.10.3.15]
    //   C3 = ... | ((prbpfilter->_6M_preamp & 1) << 6) | ((prn->tx[0].pa & 1) << 7);
    // From Thetis ChannelMaster/netInterface.c:374-383 [v2.10.3.15] SetTRXrelay
    //   if (!prn->tx[0].pa) // disable PA
    //       prbpfilter->_TR_Relay = bit & 0x1;
    //   prbpfilter->_trx_status = prbpfilter->_TR_Relay; // TXRX_STATUS
    bool    txPaDisabled{false};

    // The radio's transverter relay (TransverterTx::relay), Thetis's
    // xvtr_enable. P1: bank 16 C2 bit 0. P2: high-priority byte 1400 bit 0.
    // From Thetis ChannelMaster/networkproto1.c:662 [v2.10.3.15]
    //   C2 = (xvtr_enable & 1) | ((prn->puresignal_run & 1) << 6);
    // From Thetis ChannelMaster/netInterface.c:1381-1389 [v2.10.3.15]
    //   SetXVTREnable stores the value it is given and sends CmdHighPriority:
    //   it does not follow MOX. The radio joins it with its own transmit.
    bool    xvtrEnable{false};

    // The transmit slice is on a transverter (TransverterTx::onTransverter):
    // the P2 drive gate, which reads the IF, lets the drive through.
    bool    txOnTransverter{false};

    // "Gnd BPF2 on Tx" (Setup > Hardware Config > Antenna / ALEX, Thetis
    // chkBPF2Gnd): ground the BPF2 input while keyed, P2 Alex1 bit 8
    // (_rx2_gnd). The codec sets the bit only while ctx.mox is true; the
    // P2 connection fills this with the value taken at the TX edge, as
    // Thetis's HdwMOXChanged reads bpf2_gnd only then (P2RadioConnection::
    // setMox). Default true, as Thetis's defaultAlexSettings() ticks
    // chkBPF2Gnd on a fresh install (setup.cs:403, 33171-33187
    // [v2.10.3.15]; Thetis-Enhanced (EU2AV) setup.cs:432, 33736-33752
    // [@567a7ec]).
    bool    bpf2GndOnTx{true};

    // P1 mic-jack boost bit — bank 10 (C0=0x12) C2 bit 0 (0x01).
    // Polarity: 1 = boost on (no inversion).
    // Source: Thetis ChannelMaster/networkproto1.c:581 [v2.10.3.13]
    //   C2 = ((prn->mic.mic_boost & 1) | ...)
    // Populated by buildCodecContext() from RadioConnection::m_micBoost.
    bool    p1MicBoost{false};

    // P1 mic-jack line-in bit — bank 10 (C0=0x12) C2 bit 1 (0x02).
    // Polarity: 1 = line in active (no inversion).
    // Source: Thetis ChannelMaster/networkproto1.c:581 [v2.10.3.13]
    //   C2 = ((prn->mic.mic_boost & 1) | ((prn->mic.line_in & 1) << 1) | ...)
    // Populated by buildCodecContext() from RadioConnection::m_lineIn.
    bool    p1LineIn{false};

    // P1 mic-jack Tip/Ring polarity — bank 11 (C0=0x14) C1 bit 4 (0x10), INVERTED.
    // NereusSDR convention: true = Tip is mic (intuitive).
    // POLARITY INVERSION: wire bit is written as !p1MicTipRing.
    //   p1MicTipRing = true  → Tip is mic  → wire bit 4 = 0
    //   p1MicTipRing = false → Tip is BIAS → wire bit 4 = 1
    // Source: Thetis ChannelMaster/networkproto1.c:597 [v2.10.3.13]
    //   C1 = ... | ((prn->mic.mic_trs & 1) << 4) | ...
    //   mic_trs: 1 = Tip is BIAS/PTT (ring is mic), 0 = Tip is mic (normal).
    // Populated by buildCodecContext() from RadioConnection::m_micTipRing.
    bool    p1MicTipRing{true};

    // P1 mic-jack phantom power (bias) — bank 11 (C0=0x14) C1 bit 5 (0x20).
    // Polarity: 1 = bias on (no inversion).
    // Source: Thetis ChannelMaster/networkproto1.c:597 [v2.10.3.13]
    //   C1 = ... | ((prn->mic.mic_bias & 1) << 5) | ...
    // Populated by buildCodecContext() from RadioConnection::m_micBias.
    bool    p1MicBias{false};

    // P1 mic-jack PTT disable flag — bank 11 (C0=0x14) C1 bit 6 (0x40), direct.
    // Wire convention matches Thetis byte-for-byte:
    //   p1MicPTTDisabled = false → wire bit 6 = 0 → PTT enabled  (default)
    //   p1MicPTTDisabled = true  → wire bit 6 = 1 → PTT disabled
    //
    // From Thetis ChannelMaster/networkproto1.c:597-598 [v2.10.3.13+501e3f51]:
    //   C1 = ... | ((prn->mic.mic_ptt & 1) << 6);
    // From Thetis console.cs:19757-19764 [v2.10.3.13+501e3f51]:
    // Upstream tags preserved: //MW0LGE (from cited console.cs:19758) [v2.10.3.15]
    //   private bool mic_ptt_disabled = false;
    //   NetworkIO.SetMicPTT(Convert.ToInt32(mic_ptt_disabled));
    //
    // Field renamed from p1MicPTT for issue #182 to make the storage name
    // match Thetis MicPTTDisabled / mic_ptt_disabled exactly.  This eliminates
    // the prior P1/P2 setter polarity mismatch where one took "enabled" and
    // the other took "disabled" under the same setMicPTT(bool) signature.
    // Populated by buildCodecContext() from RadioConnection::m_micPTTDisabled.
    bool    p1MicPTTDisabled{false};

    // Mic line-in gain — prn->mic.line_in_gain, 5-bit (0-31).
    // Source: Thetis ChannelMaster/networkproto1.c:600 [v2.10.3.13]
    //   C2 = (prn->mic.line_in_gain & 0b00011111) | ((prn->puresignal_run & 1) << 6);
    // P1 wire: bank 11 C2 low 5 bits.
    // P2 wire: byte 51 of CmdHighPriority (already plumbed via P2's m_mic.lineInGain).
    int     p1LineInGain{0};

    // PureSignal feedback running flag — prn->puresignal_run.
    // Source: Thetis ChannelMaster/networkproto1.c:600 [v2.10.3.13]
    // P1 wire: bank 11 C2 bit 6.
    // Distinct from BoardCapabilities.hasPureSignal (capability) and from
    // TransmitModel::puresignalEnabled (user toggle) — this tracks whether
    // the PureSignal feedback DDC routing is currently *active* on the wire.
    // Wired in Task 2.5 to TransmitModel::puresignalEnabled until 3M-4 lights
    // up the actual feedback DDC routing.
    bool    p1PuresignalRun{false};

    // Phase 3M-4 Task 17 P1 follow-up: PureSignal nDdc state for the
    // bank-2/3 (RX1/RX2 VFO DDC) freq-override gate.  Captured from
    // P1RadioConnection::m_psNDdc by buildCodecContext() — itself populated
    // from PsDdcConfig.nDdc when the per-board P1 codec
    // (P1CodecHl2/P1CodecStandard) runs applyPureSignalDdcConfig.
    //
    // Source: mi0bot ChannelMaster/networkproto1.c:985 + 1000
    // [v2.10.3.13-beta2] (byte-for-byte identical to ramdor :487 + :502
    // [v2.10.3.13]):
    //   if ((nddc == 2) && (XmitBit == 1) && (prn->puresignal_run))
    //       ddc_freq = prn->tx[0].frequency;
    // Triggers on HermesII / ANAN10E / ANAN100B (nddc==2 boards) only;
    // HL2 / Hermes / ANAN10 / ANAN100 (nddc==4) skip the override because
    // the firmware handles freq routing internally via cntrl1=4 ADC-to-DDC
    // steering set in P1CodecHl2::applyPureSignalDdcConfig from mi0bot
    // console.cs:8486 [v2.10.3.13-beta2].
    int     p1PsNDdc{2};

    // The radio model the operator connected, as Setup names it. Thetis's
    // UpdateDDCs switches on HardwareSpecific.Model, and P1CodecStandard
    // serves several of its cases with one class, so the DDC assignment
    // reads the model to tell them apart. Seeded by
    // RadioModel::currentCodecContext() and P1RadioConnection::
    // buildCodecContext() from HardwareProfile::model. The default FIRST
    // names no model, so a bare CodecContext{} in a test never takes a
    // model-keyed branch it did not ask for.
    HPSDRModel model{HPSDRModel::FIRST};

    // User digital outputs — prn->user_dig_out, low 4 bits (0-15).
    // Source: Thetis ChannelMaster/networkproto1.c:601 [v2.10.3.13+501e3f51]
    //   C3 = prn->user_dig_out & 0b00001111;
    // P1 wire: bank 11 C3 low 4 bits.
    // Drives the 4 user-controllable digital pins on the radio's accessory
    // header (Penny / Hermes Ctrl board). UI added in Task 4.3 (Setup →
    // Hardware → OC Outputs → "User Dig Out 1..4"), gated on
    // BoardCapabilities.hasPennyLane.
    quint8  p1UserDigOut{0};

    // RX VFO frequency words (Hz, raw, no phase-word conversion on P1).
    quint64 rxFreqHz[7]{};
    quint64 txFreqHz{0};

    // P2 NCO phase-word frequency-correction factor.
    // Source: setup.cs:14036-14050 udHPSDRFreqCorrectFactor_ValueChanged →
    //   NetworkIO.FreqCorrectionFactor (0.999... / 1.000... trims ppm error).
    //   P2RadioConnection populates this from CalibrationController::
    //   effectiveFreqCorrectionFactor(); codecs fold it into hzToPhaseWord().
    //   Default 1.0 → byte-identical to pre-calibration output. [@501e3f5]
    double  freqCorrectionFactor{1.0};

    // Sample rate code (0=48k, 1=96k, 2=192k, 3=384k).
    int     sampleRateCode{0};

    // Number of active DDCs (NDDC), 1..7.
    int     activeRxCount{1};

    // OC output byte (bank 0 C2). Phase D will drive this from OcMatrix.
    quint8  ocByte{0};

    // The Anvelina PRO3 DX open collector outputs (AnvelinaDxOutputs::
    // wireByte): Protocol 2 high-priority byte 1397 and Protocol 1 bank 17
    // C1, both ANVELINAPRO3 only. Thetis's prn->oc_output_extras.
    quint8  ocExtrasByte{0};

    // ADC-to-DDC routing — historical NereusSDR field that absorbs the
    // P2 cntrl1 + cntrl2 bytes from `UpdateDDCs` (Thetis console.cs:8531
    // `NetworkIO.SetADC_cntrl1` / 8532 `SetADC_cntrl2` [v2.10.3.13]).
    // On P2 it correctly drives the per-DDC ADC-assign bytes (CmdRx bytes
    // 17/23/29/35) via composeCmdRx. NOT used by the P1 wire (see
    // `p1AdcCntrl` below): NereusSDR P1 codecs used to read this for
    // bank 4 C1/C2 too, which conflated UpdateDDCs's cntrl1 with the
    // separate `P1_adc_cntrl` Thetis global — a real port-fidelity bug
    // surfaced while diagnosing #263. The P1 codecs now read
    // `p1AdcCntrl` for bank 4; `adcCtrl` is retained for any
    // P2-specific code path still reading it.
    //
    // Seeded by RadioModel::currentCodecContext() from defaultRxAdcCtrl()
    // below. The struct default stays 0 so a bare CodecContext{} in a unit
    // test describes "no ADC routing asked for" rather than silently
    // asserting a board shape the test never named.
    quint16 adcCtrl{0};

    // P1-specific ADC routing (Thetis `P1_adc_cntrl` global; 14 bits,
    // 2 bits per DDC, layout 6655...1100 per console.cs:15120 [v2.10.3.13]).
    //
    // Source-of-truth for P1 bank 4 C1/C2 wire bytes per Thetis
    // networkproto1.c:519-520 [v2.10.3.13]:
    //   C1 = P1_adc_cntrl & 0xFF;
    //   C2 = (P1_adc_cntrl >> 8) & 0b0011111111;
    //
    // Thetis `P1_adc_cntrl` lives in netInterface.c as the storage
    // target of SetADC_cntrl_P1, which is called only from
    // console.cs:7325-7328 UpdateRXADCCtrlP1(), which fires only when
    // the user touches `radP1DDC*ADC*` radio buttons in Setup. The
    // cntrl1 value UpdateDDCs computes (and which we still carry through
    // `adcCtrl` for P2) is independent — that path maps to
    // prn->rx[i].rx_adc (P2 wire bytes) only.
    //
    // P1RadioConnection populates this from m_p1AdcCntrl, which defaults
    // to 0 for 1-ADC boards (Hermes / HermesII / HL2) and 4 for 2-ADC
    // boards (Angelia / Orion / OrionMkII / Saturn / G2). The 0 default
    // for 1-ADC matches the wire bytes observed on a working
    // Thetis-driven ANAN-10E on 2026-05-09; the 4 default for 2-ADC
    // matches Thetis fresh-install (console.cs:15120 initializer). Per-MAC
    // AppSettings override via `hardware/<mac>/p1AdcCntrl`.
    quint16 p1AdcCntrl{0};

    // p1AdcCntrl is that per-MAC override, which is sent unchanged: no slot
    // follows a slice onto the RX2 jack. RadioModel::currentCodecContext
    // sets it.
    bool p1AdcCntrlOverridden{false};

    // Antenna selection (bank 0 C4 low 2 bits).
    int     antennaIdx{0};

    // RX-only input mux (bank 0 C3 bits 5-6).
    // 0=none, 1=RX1_In (bit5), 2=RX2_In (bit6), 3=XVTR_Rx_In (bits5+6).
    // Source: Thetis netInterface.c:479-481, networkproto1.c:456-461
    // [v2.10.3.13 @501e3f5]
    int     rxOnlyAnt{0};

    // _Rx_1_Out relay (RX-Bypass-Out). Bank 0 C3 bit 7.
    // Source: Thetis networkproto1.c:455 [v2.10.3.13 @501e3f5]
    bool    rxOut{false};

    // Alex receive attenuator as Thetis SetAlexAtten holds it: bit 1
    // _20_dB_Atten, bit 0 _10_dB_Atten. P1 bank 0 C3 bits 1/0
    // (networkproto1.c:453 [v2.10.3.15]); P2 Alex0 bits 13/14 (network.h:
    // 284-285 [v2.10.3.15]). Always 0 on a Mk II BPF board.
    int     alexAttenBits{0};

    // Mk II BPF board flag — true for ORIONMKII / ANAN-7000D / ANAN-8000D /
    // ANAN_G2 / ANAN_G2_1K / ANVELINAPRO3 (anything routed through the Mk II
    // band-pass-filter board). Drives the rx-only relay encoding split in
    // P2CodecOrionMkII::buildAlex0().
    //
    // Source: Thetis ChannelMaster/netInterface.c:461-477 [v2.10.3.13 @501e3f51]
    // (the `if (mkiibpf)` branch in SetAntBits). When set, the wire layer
    // routes RX-only selections to `_10_dB_Atten` (bit 14, "RX MASTER IN SEL"
    // RL22) instead of `_Rx_1_Out` (bit 11, RL17 RX BYPASS OUT) for every
    // RX-only path except EXT2 (rx_only_ant==1) and transmit.
    //
    // Populated by P2RadioConnection::buildCodecContext() from
    // m_hardwareProfile.mkiiBpf (HardwareProfile.cpp:137-172).
    bool    mkiiBpf{false};

    // Duplex / diversity (bank 0 C4 bits 2 + 7).
    bool    duplex{true};
    bool    diversity{false};

    // The radio keyer's settings, P1 banks 12 C2 bit 6, C3, C4; 13 C1-C3;
    // 14 C1-C4 (Thetis networkproto1.c:618-646 [v2.10.3.15]). Sent at all
    // times, as Thetis does; `cw.enable` follows R-CW-07. The P2 codec reads
    // the p2Cw* fields above, which the P2 connection fills from the same
    // CwWireState.
    CwWireState cw;

    // HL2-only state (mi0bot networkproto1.c:1162-1176, banks 17-18).
    int     hl2PttHang{0};       // 5-bit
    int     hl2TxLatency{0};     // 7-bit
    bool    hl2ResetOnDisconnect{false};
};

/// Board-gated seed for `CodecContext::adcCtrl` (the P2 per-DDC ADC routing
/// word: `cntrl1` in the low byte, `cntrl2` in the high byte).
///
/// From Thetis console.cs:15099 [v2.10.3.15]:
///   private int rx_adc_ctrl1 = 4;
/// From Thetis console.cs:15135 [v2.10.3.15]:
///   private int rx_adc_ctrl2 = 0;
///
/// The 4 is not an opaque constant. The word is two bits per DDC, and
/// Thetis's own composer spells the encoding out one line at a time at
/// setup.cs:16928-16942 [v2.10.3.15]:
///   if (radDDC1ADC1.Checked) val += 1 << 2; // bits 3 & 2 set to 01 => DDC1 to ADC1
/// so 4 means exactly "DDC1 on ADC1, every other DDC on ADC0", and
/// console.cs:15117-15131 [v2.10.3.15] decodes it back the same way
/// (`mask = 3 << (ddc * 2)`, with adcCtrl2 covering DDC4-7 as DDC(n-4)).
///
/// Why it matters: the diversity DDC0/DDC1 sync pair has to straddle both
/// physical inputs. Left at 0 the pair sits on ADC0 twice, which is one
/// antenna combined with itself and no diversity at all. NereusSDR shipped
/// that way on Protocol 2 because nothing ever assigned `adcCtrl`.
///
/// Why this gates on ADC count when Thetis does not: upstream keeps the 4 in
/// one global and lets each board's UpdateDDCs branch decide whether to read
/// it. The 1-ADC branches never do, hardcoding cntrl1 instead
/// (console.cs:8399 / 8443 / 8455 [v2.10.3.15]), so the global is harmless
/// there. NereusSDR has more than one consumer of the seed, so gating at the
/// source is the cheaper invariant: a 1-ADC board is never handed an ADC1
/// selector in the first place. Same shape as the Protocol 1 seed at
/// P1RadioConnection.cpp applyBoardQuirks().
constexpr quint16 defaultRxAdcCtrl(int adcCount) noexcept
{
    // Low byte = rx_adc_ctrl1, high byte = rx_adc_ctrl2 (0 upstream, and
    // NereusSDR has no control that would move DDC4-7 off ADC0 either).
    return (adcCount >= 2) ? quint16(0x0004) : quint16(0x0000);
}

// PureSignal DDC config bytes/words emitted by per-board codec.
// Consumed by ReceiverManager::updateDdcAssignment() (Phase 3M-4 Task 6)
// during MOX+PS-on transitions.
//
// Field semantics: ported verbatim from Thetis console.cs:8186-8538
// UpdateDDCs() [v2.10.3.13] (and mi0bot console.cs:8409-8488
// [v2.10.3.13-beta2] for HL2 deltas).  Each codec subclass returns a
// PsDdcConfig populated to match its per-HpsdrModel branch in the
// upstream switch statement.
//
// This is the wire-byte map; the consumer applies it via:
//   NetworkIO.EnableRxs(ddcEnable)            // console.cs:8527
//   NetworkIO.EnableRxSync(0, syncEnable)     // console.cs:8528
//   NetworkIO.SetDDCRate(i, rate[i]) for i<4  // console.cs:8529-8530
//   NetworkIO.SetADC_cntrl1(cntrl1)           // console.cs:8531
//   NetworkIO.SetADC_cntrl2(cntrl2)           // console.cs:8532
//   NetworkIO.Protocol1DDCConfig(p1DdcConfig, P1_diversity, p1RxCount, nDdc)
//                                             // console.cs:8534
struct PsDdcConfig {
    uint8_t  cntrl1     = 0;     // ADC control register 1
    uint8_t  cntrl2     = 0;     // ADC control register 2
    uint32_t rate[8]    = {};    // Per-DDC sample rates (Hz)
    uint8_t  ddcEnable  = 0;     // Bit mask of enabled DDCs (DDC0=1, DDC1=2, DDC2=4, DDC3=8)
    uint8_t  syncEnable = 0;     // Bit mask of synced DDCs
    int      p1DdcConfig = 0;    // P1-only board-config code (see UpdateDDCs branches)
    int      p1RxCount  = 0;     // P1-only RX count for state-machine
    int      nDdc       = 0;     // Total DDC count for this board family

    // Phase 3M-4 mi0bot audit: per-board PS feedback / TX-monitor DDC indices
    // for PsccPump dispatch.  Different board families place the PS pair on
    // different DDC slots:
    //
    //   nddc=2 (HermesII / ANAN-10E / ANAN-100B):
    //       psFbDdc=0, txMonDdc=1 — networkproto1.c:984 bank-2/3 freq override
    //       forces DDC0+DDC1 to TX freq during PS-MOX
    //   nddc=4 (Hermes / G2E / HL2 / ANAN-10 / ANAN-100):
    //       psFbDdc=2, txMonDdc=3 — networkproto1.c MetisRead case 4
    //       `twist(spr, 2, 3, 1)` pairs DDC2+DDC3. GetDDC() confirms
    //       `psrx=2, pstx=3` for PS-MOX on both: Thetis console.cs:8728-8733
    //       for Hermes / G2E, mi0bot console.cs:8757-8762 for the HL2.
    //       DdcAssignment::psFwdDdc / psRevDdc from P1CodecStandard and
    //       P1CodecHl2 applyDdcAssignment carry the same pair (the HL2 one
    //       said 0/1 until 2026-09-24; tst_codec_ps_ddc_config pins both).
    //   nddc=5 on Protocol 1 (Orion class, AnvelinaPro3, RedPitaya,
    //   ANAN-G2 / G2-1K):
    //       psFbDdc=3, txMonDdc=4: networkproto1.c MetisRead case 5
    //       `twist(spr, 3, 4, 1)` pairs slots 3+4 (slots 0+1 are RX1 and its
    //       diversity partner); GetDDC Protocol 1 cases 5 and 7: psrx = 3;
    //       pstx = 4 (Thetis console.cs:8651-8702 [v2.10.3.15]).
    //   Saturn-class on Protocol 2:
    //       psFbDdc=0, txMonDdc=1 — P2 network.c:936-945 unconditional
    //       freq override
    //
    // From Thetis cmaster.cs:533-534 [v2.10.3.13]:
    //   SetPSRxIdx(0, 0);   // ps_rx_idx points to data[0] in InboundBlock
    //   SetPSTxIdx(0, 1);   // ps_tx_idx points to data[1]
    // Those constants refer to STREAM indices in the InboundBlock data**
    // array (always 0/1 because twist() always pairs into data[0]+data[1]).
    // NereusSDR's PsccPump consumes raw per-DDC streams from
    // RadioConnection::iqDataReceived(ddcIndex, samples) so it needs the
    // actual DDC indices, which depend on the per-board read-loop dispatch.
    //
    // GetDDC(), mi0bot console.cs:8579 (HL2) and Thetis console.cs:8550:
    //   HL2 P1 PS-MOX (case 5):  rx1=0, rx2=1, psrx=2, pstx=3
    //   HermesII P1 PS-MOX:      psrx=0, pstx=1
    //   Saturn-class P2 PS-MOX:  rx1=2, rx2=3 (DDC0+DDC1 implicit PS pair)
    //
    // Both default to -1, meaning "this config carries no PS pair".  Every
    // PS-MOX branch of every codec assigns both explicitly, including the
    // families whose real pair IS (0, 1): the nddc=2 group above, and every
    // Saturn-class P2 branch.  0 and 1 stay fully expressible and are still
    // what those boards emit; the sentinel only distinguishes "PS is parked
    // on Stream0/Stream1" from "PS is not running at all".
    //
    // The pair used to default to (0, 1) instead, which conflated those two
    // states: no branch outside PS-MOX assigns the fields, so a plain RX
    // config still looked like a configured pair.
    // P1RadioConnection::parseEp6Frame gates its paired emit on both indices
    // being non-negative, so it materialised two QVector copies and emitted
    // one signal per EP6 frame on the connection thread, up to roughly 5000
    // times a second at 192 kHz, for a PsccPump that dropped every one of
    // them on its !m_active guard.  Measured on a live HL2 at 201,400
    // samples/sec with PureSignal switched off.
    int      psFbDdc    = -1;    // PS feedback DDC index (-1 = no PS pair)
    int      txMonDdc   = -1;    // TX monitor DDC index (-1 = no PS pair)
};

} // namespace NereusSDR

// Phase 3M-4 Task 6: PsDdcConfig must round-trip through Qt's signal/slot
// queue (ReceiverManager::ddcConfigChanged → RadioConnection consumer) and
// through QSignalSpy in tests, so it needs a metatype declaration.
Q_DECLARE_METATYPE(NereusSDR::PsDdcConfig)
