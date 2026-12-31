// =================================================================
// src/core/MicProfileManager.cpp  (NereusSDR)
// =================================================================
//
// NereusSDR-original file. The mic-profile-bank API is a port of the
// Thetis comboTXProfile / Setup → TX Profile editor flow:
//   setup.cs:9505-9543 [v2.10.3.13] — comboTXProfileName_SelectedIndexChanged
//   setup.cs:9545-9612 [v2.10.3.13] — btnTXProfileSave_Click
//   setup.cs:9615-9656 [v2.10.3.13] — btnTXProfileDelete_Click
//
// =================================================================
//
// Modification history (NereusSDR):
//   2026-12-29 - CompanderOn (PROC on/off) is profile content, as in
//                 Thetis setup.cs:3629 and 9341 [v2.10.3.15]. A profile saved
//                 or exported without it leaves PROC as it is. Brian Sutton
//                 (W4KZO), AI-assisted via Anthropic Claude Code.
//   2026-10-13 - Notify profile consumers when the MAC scope changes to
//                 an existing bank, preserving same-scope load idempotence.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-04 — Align the profile two-tone default with the full-envelope
//                 transmit-model default for PS3 calibration. J.J. Boyd
//                 (KG4VCF), with OpenAI Codex assistance.
//   2026-04-28 — Original implementation for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted implementation via
//                 Anthropic Claude Code.
//                 Phase 3M-1c chunk F (F.1-F.6) — see header comment.
//   2026-04-29 — Phase 3M-3a-i Batch 4 (Task A.2): factory-profile
//                 seed extension by J.J. Boyd (KG4VCF), with
//                 AI-assisted transformation via Anthropic Claude
//                 Code.  load() now seeds Default + 21 Thetis
//                 factory profiles on first launch (port of
//                 database.cs AddTXProfileTable bIndcludeExtraProfiles
//                 block, lines 4545-9354 [v2.10.3.13]).
//   2026-09-25 - R-R3-49 (parity Task 3): a remote window's manager
//                 mirrors the Core's profiles and asks the Core to select,
//                 save and delete (setStationMirror and friends); it never
//                 touches AppSettings. NereusSDR-original. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-25 - R-R3-49 (parity Task 4): the EQUseLegacy key (the TX EQ
//                 dialog's Legacy EQ box), default True as every Thetis
//                 factory profile sets it (database.cs:4552 [v2.10.3.15]).
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-30 - Radio codec: a profile's Mic_LineInGain no longer
//                 overrides the index its Line_Input_Level gives. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-09 - Two-tone leaves TX profiles: the eight TwoTone* keys are
//                 no longer saved, seeded or restored by a profile, as
//                 Thetis TX profiles carry none (database.cs:4299
//                 [v2.10.3.15]). J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-11-17 - One profile to and from a file: importProfile,
//                 normalizedProfileName, readStoredProfile and
//                 liveProfileValues; the station requester carries the
//                 imported values (StationRequest::Import). Brian Sutton
//                 (W4KZO), AI-assisted via xAI Grok.
//   2026-11-22 - Import checks the name (profileNameRefusal, which save
//                 also uses) and every value (importValuesRefusal), with a
//                 plain reason; this radio's wiring keys stay as they are
//                 (radioWiringKeys); a file with no settings is refused; a
//                 remote window hears the Core's answer. A name with two
//                 underscores in a row is refused (the settings file's
//                 escapes); the page can take the refusal of the save an
//                 export waits on (setStationExportSaveWaiting). J.J. Boyd
//                 (KG4VCF), AI-assisted via Claude Code.
//   2026-11-25 - A name is refused only when its keys would not come back
//                 from the settings file (AppSettings::keySurvivesFile). A
//                 request carries its command id, and the page claims the
//                 answer to its own (claimStationRequest, in place of
//                 setStationExportSaveWaiting). J.J. Boyd (KG4VCF),
//                 AI-assisted via Claude Code.
// =================================================================

// no-port-check: NereusSDR-original file; Thetis-derived handler logic
// is cited inline below.

#include "MicProfileManager.h"

#include "AppSettings.h"
#include "LogCategories.h"
#include "models/TransmitModel.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QLoggingCategory>

#include <algorithm>
#include <cmath>

namespace NereusSDR {

namespace {

QString profilePathPrefix(const QString& mac)
{
    return QStringLiteral("hardware/%1/tx/profile/").arg(mac);
}

QString profileFieldKey(const QString& mac, const QString& name, const QString& field)
{
    return profilePathPrefix(mac) + name + QLatin1Char('/') + field;
}

QString manifestKey(const QString& mac)
{
    return profilePathPrefix(mac) + QStringLiteral("_names");
}

QString activeKey(const QString& mac)
{
    return profilePathPrefix(mac) + QStringLiteral("active");
}

// ---------------------------------------------------------------------------
// 101 live-field keys captured per profile.  Order matches the table in the
// chunk-F + 3M-3a-i / ii / iii task specs (tools/script-friendly: sorted by
// group).
//   15 mic/VOX/MON            (3M-1c F; the eight two-tone keys left
//                              profiles 2026-10-09)
// + 27 EQ/Lev/ALC             (3M-3a-i G)
// + 41 CFC/CPDR/CESSB/PhRot   (3M-3a-ii G)
// +  1 TXParaEQData blob      (3M-3a-ii follow-up Batch 6)
// +  2 FilterLow/FilterHigh   (Plan 4 Cluster A D1)
// +  2 line_in_gain/user_dig_out (P1 full-parity Task 2.4)
// + 11 DEXP envelope/ratios/look-ahead/SCF (3M-3a-iii Tasks 7-10)
// +  1 EQUseLegacy            (R-R3-49 parity Task 4)
// ---------------------------------------------------------------------------
const QStringList& liveKeyList()
{
    static const QStringList kKeys = {
        // Mic / VOX / MON (15 of which 14 are persisted live by TransmitModel
        // L.2 — micMute is excluded from per-MAC TX persistence by the safety
        // rule, but IS captured here because a profile carries a snapshot
        // including the mic in/out state at save-time).  Plus Mic_Source.
        QStringLiteral("MicGain"),
        QStringLiteral("Mic_Input_Boost"),
        QStringLiteral("Mic_XLR"),
        QStringLiteral("Line_Input_On"),
        QStringLiteral("Line_Input_Level"),
        QStringLiteral("Mic_TipRing"),
        QStringLiteral("Mic_Bias"),
        QStringLiteral("Mic_PTT_Disabled"),
        // line_in_gain + user_dig_out (Task 2.4 of P1 full-parity epic):
        // bundled in profiles so a saved profile carries the wire-bit state.
        QStringLiteral("Mic_LineInGain"),
        QStringLiteral("Mic_UserDigOut"),
        QStringLiteral("Dexp_Threshold"),
        QStringLiteral("VOX_GainScalar"),
        QStringLiteral("VOX_HangTime"),
        QStringLiteral("AntiVox_Gain"),
        // 3M-3a-iv post-bench refactor (Option A): AntiVox_Source_VAX bundle
        // key dropped alongside the antiVoxSourceVax property.
        QStringLiteral("MonitorVolume"),
        QStringLiteral("Mic_Source"),
        // Two-tone is not profile content. Thetis TX profiles carry no
        // two-tone fields (database.cs:4299 AddTXProfileTable [v2.10.3.15]);
        // the level is a Setup value (setup.Designer.cs:62144-62173
        // [v2.10.3.15]). TransmitModel persists the live two-tone settings
        // under hardware/<mac>/tx/TwoTone*.
        // ── 3M-3a-i G — TX EQ + Leveler + ALC (27 keys) ───────────────────
        // EQ enable + preamp + 10 band gains + 10 band frequencies (22 keys).
        // Defaults from Thetis database.cs:4552-4594 [v2.10.3.13] (TXProfile
        // schema) + WDSP TXA.c:111-128 (create_eqp G[]/F[] vectors).
        // EQ globals (eq/nc, eq/mp, eq/ctfmode, eq/wintype) are intentionally
        // NOT bundled — they are radio-wide DSP settings, not per-profile.
        QStringLiteral("TXEQEnabled"),
        QStringLiteral("TXEQPreamp"),
        QStringLiteral("TXEQ1"),
        QStringLiteral("TXEQ2"),
        QStringLiteral("TXEQ3"),
        QStringLiteral("TXEQ4"),
        QStringLiteral("TXEQ5"),
        QStringLiteral("TXEQ6"),
        QStringLiteral("TXEQ7"),
        QStringLiteral("TXEQ8"),
        QStringLiteral("TXEQ9"),
        QStringLiteral("TXEQ10"),
        QStringLiteral("TxEqFreq1"),
        QStringLiteral("TxEqFreq2"),
        QStringLiteral("TxEqFreq3"),
        QStringLiteral("TxEqFreq4"),
        QStringLiteral("TxEqFreq5"),
        QStringLiteral("TxEqFreq6"),
        QStringLiteral("TxEqFreq7"),
        QStringLiteral("TxEqFreq8"),
        QStringLiteral("TxEqFreq9"),
        QStringLiteral("TxEqFreq10"),
        // TX EQ parametric blob (1) — Phase 3M-3a-ii follow-up Batch 6.
        // Opaque gzip+base64url envelope produced by ParaEqEnvelope wrapping
        // the ParametricEqWidget JSON; mirror of CFCParaEQData (Batch 4) for
        // the TX EQ slot.  No Thetis database.cs row — TXProfile column ships
        // empty until ucParametricEq populates it.
        QStringLiteral("TXParaEQData"),
        // The TX EQ dialog's Legacy EQ box (1), R-R3-49 (parity Task 4).
        // Thetis keeps it with the TX profile: setup.cs:3615 [v2.10.3.15]
        //   dr["EQUseLegacy"] = console.EQForm.UsingLegacyEQ;
        QStringLiteral("EQUseLegacy"),
        // Leveler (3 keys) — database.cs:4584-4588 [v2.10.3.13].
        QStringLiteral("Lev_On"),
        QStringLiteral("Lev_MaxGain"),
        QStringLiteral("Lev_Decay"),
        // ALC (2 keys) — database.cs:4592-4594 [v2.10.3.13].
        QStringLiteral("ALC_MaximumGain"),
        QStringLiteral("ALC_Decay"),
        // ── 3M-3a-ii G — CFC + CPDR + CESSB + PhRot (42 keys) ─────────────
        // Bundles the new TransmitModel TX-chain properties added in Batch 2
        // and ports the CFC / CPDR / CESSB / PhRot columns byte-for-byte from
        // the 21 Thetis factory TX profiles in database.cs:AddTXProfileTable
        // [v2.10.3.13].
        // Phase Rotator (4) — database.cs:4726-4730 [v2.10.3.13].
        QStringLiteral("CFCPhaseRotatorEnabled"),
        QStringLiteral("CFCPhaseReverseEnabled"),
        QStringLiteral("CFCPhaseRotatorFreq"),
        QStringLiteral("CFCPhaseRotatorStages"),
        // CFC scalars (4) — database.cs:4724-4733 [v2.10.3.13].
        QStringLiteral("CFCEnabled"),
        QStringLiteral("CFCPostEqEnabled"),
        QStringLiteral("CFCPreComp"),
        QStringLiteral("CFCPostEqGain"),
        // CFC profile arrays (30) — database.cs:4735-4766 [v2.10.3.13].
        QStringLiteral("CFCPreComp0"),
        QStringLiteral("CFCPreComp1"),
        QStringLiteral("CFCPreComp2"),
        QStringLiteral("CFCPreComp3"),
        QStringLiteral("CFCPreComp4"),
        QStringLiteral("CFCPreComp5"),
        QStringLiteral("CFCPreComp6"),
        QStringLiteral("CFCPreComp7"),
        QStringLiteral("CFCPreComp8"),
        QStringLiteral("CFCPreComp9"),
        QStringLiteral("CFCPostEqGain0"),
        QStringLiteral("CFCPostEqGain1"),
        QStringLiteral("CFCPostEqGain2"),
        QStringLiteral("CFCPostEqGain3"),
        QStringLiteral("CFCPostEqGain4"),
        QStringLiteral("CFCPostEqGain5"),
        QStringLiteral("CFCPostEqGain6"),
        QStringLiteral("CFCPostEqGain7"),
        QStringLiteral("CFCPostEqGain8"),
        QStringLiteral("CFCPostEqGain9"),
        QStringLiteral("CFCEqFreq0"),
        QStringLiteral("CFCEqFreq1"),
        QStringLiteral("CFCEqFreq2"),
        QStringLiteral("CFCEqFreq3"),
        QStringLiteral("CFCEqFreq4"),
        QStringLiteral("CFCEqFreq5"),
        QStringLiteral("CFCEqFreq6"),
        QStringLiteral("CFCEqFreq7"),
        QStringLiteral("CFCEqFreq8"),
        QStringLiteral("CFCEqFreq9"),
        // CFC blob (1) — database.cs:4768 [v2.10.3.13]; opaque, forward-compat.
        QStringLiteral("CFCParaEQData"),
        // CPDR (2) — From Thetis database.cs:4339,4583-4584 [v2.10.3.15].
        QStringLiteral("CompanderOn"),
        QStringLiteral("CompanderLevel"),
        QStringLiteral("AM_Carrier_Level"),
        // CESSB (1) — database.cs:4689 [v2.10.3.13].
        QStringLiteral("CESSB_On"),
        // ── Plan 4 D1 — TX filter bandwidth (2 keys) ───────────────────────
        // NereusSDR-original. Defaults 100/2900 (USB voice typical SSB).
        QStringLiteral("FilterLow"),
        QStringLiteral("FilterHigh"),
        // ── 3M-3a-iii Tasks 7-10 — DEXP downward-expander (11 keys) ────────
        // Bundles the new TransmitModel DEXP properties added in Tasks 7-10
        // (envelope, gate ratios, look-ahead, side-channel filter).  Defaults
        // sourced from Thetis setup.Designer.cs:44755-45250 [v2.10.3.13]
        // (grpDEXPVOX + grpDEXPLookAhead + grpSCF on tpDSPVOXDE).  All 11
        // properties persist (no PTT-safety carve-out — DEXP only gates audio
        // already being processed, it cannot accidentally key the radio).
        QStringLiteral("DEXP_Enabled"),
        QStringLiteral("DEXP_DetectorTauMs"),
        QStringLiteral("DEXP_AttackTimeMs"),
        QStringLiteral("DEXP_ReleaseTimeMs"),
        QStringLiteral("DEXP_ExpansionRatioDb"),
        QStringLiteral("DEXP_HysteresisRatioDb"),
        QStringLiteral("DEXP_LookAheadEnabled"),
        QStringLiteral("DEXP_LookAheadMs"),
        QStringLiteral("DEXP_LowCutHz"),
        QStringLiteral("DEXP_HighCutHz"),
        QStringLiteral("DEXP_SideChannelFilterEnabled"),
    };
    return kKeys;
}

// ---------------------------------------------------------------------------
// 3M-3a-i Batch 4 (Task A.2) — factory profile bank.
//
// Ports the 21 Thetis factory TX profiles VERBATIM from
// database.cs:AddTXProfileTable [v2.10.3.13]:
//   * Default          (database.cs:4545-4770)   — always seeded
//   * Default DX       (database.cs:4777-5000)   — always seeded
//   * Digi 1K@1500     (database.cs:5009-5231)   — bIndcludeExtraProfiles
//   * Digi 1K@2210     (database.cs:5239-5461)
//   * AM               (database.cs:5468-5690)
//   * Conventional     (database.cs:5697-5919)
//   * D-104            (database.cs:5926-6148)
//   * D-104+CPDR       (database.cs:6155-6377)
//   * D-104+EQ         (database.cs:6384-6606)
//   * DX / Contest     (database.cs:6613-6835)
//   * ESSB             (database.cs:6842-7064)
//   * HC4-5            (database.cs:7071-7293)
//   * HC4-5+CPDR       (database.cs:7300-7522)
//   * PR40+W2IHY       (database.cs:7529-7751)
//   * PR40+W2IHY+CPDR  (database.cs:7758-7980)
//   * PR781+EQ         (database.cs:7987-8209)
//   * PR781+EQ+CPDR    (database.cs:8216-8438)
//   * SSB 2.8k CFC     (database.cs:8445-8667)
//   * SSB 3.0k CFC     (database.cs:8674-8896)
//   * SSB 3.3k CFC     (database.cs:8903-9125)
//   * AM 10k CFC       (database.cs:9132-9354)
//
// In Thetis the "extra profiles" group (Digi 1K@1500 onward) is gated
// by the bIndcludeExtraProfiles flag, which is true for the seed
// table "TXProfileDef" at database.cs:241 [v2.10.3.13] (this is the
// pristine factory set users restore from).  NereusSDR ships ALL
// factory profiles on every fresh install so users have the same
// bank Thetis users would see after a "restore defaults" — keeping
// the userland parity invariant from
// `feedback_thetis_userland_parity` and `feedback_thetis_parity_over_local_optimization`.
//
// Per-profile only the keys that DEVIATE from defaultProfileValues()
// are stored as overrides — the seed pipeline merges them into a
// full default hash before writing to AppSettings.  This keeps the
// override tables compact and matches the bit-for-bit layout of the
// Thetis source rows (columns absent from the override hash inherit
// defaultProfileValues, which already carries the database.cs row
// values for the live-fields-only subset).
//
// All TXEQ band/freq numeric values, MicGain, Lev_*, and ALC_*
// values come byte-for-byte from the cited source lines.  Do NOT
// "improve" or round any value — see CLAUDE.md "Constants and
// Magic Numbers" rule.
// ---------------------------------------------------------------------------

struct FactoryProfile {
    QString name;
    QHash<QString, QVariant> overrides;  // keys that deviate from defaultProfileValues()
};

// Helper: build the full 22-key EQ portion for a factory profile.  All 21
// Thetis factory profiles set TXEQ1..10 + TxEqFreq1..10 explicitly in
// database.cs, so we must encode every value byte-for-byte (NereusSDR's
// defaultProfileValues() uses WDSP defaults like {-12,-12,-12,-1,1,4,9,
// 12,-10,-10} which DIVERGE from the Thetis row defaults).
//
// Two convenience makers cover the EQ shapes seen in the Thetis source:
//   eqAllZeros()  — TXEQ1..10 = 0, freq grid 32/63/.../16000 (the
//                   default EQ-off row used by Default DX, AM, ESSB,
//                   Digi, HC4-5, PR40+W2IHY, DX/Contest, Conventional)
//   eqD104()      — TXEQ1=7, TXEQ2=3, TXEQ3=4, TXEQ4..10=0, default freq grid
//   eqPr781Eq()   — TXEQ1=-6, TXEQ2=2, TXEQ3=8, TXEQ4..10=0, default freq grid
//   eqPr781EqCpdr() — TXEQ1=-8, TXEQ2=3, TXEQ3=7, TXEQ4..10=0, default freq grid
//   eqSsbCfc()    — TXEQ1..10 from the CFC bell-curve row, custom freq grid
//                   (30/70/300/500/1k/2k/3k/4k/5k/6k Hz).
//
// All maker functions take their cite line numbers as parameters so the
// inline-tag preservation script can verify the cited Thetis source rows.
QHash<QString, QVariant> eqAllZeros()
{
    QHash<QString, QVariant> out;
    for (int i = 1; i <= 10; ++i) {
        out.insert(QStringLiteral("TXEQ%1").arg(i),       QStringLiteral("0"));
    }
    static const int kF[10] = {32, 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000};
    for (int i = 0; i < 10; ++i) {
        out.insert(QStringLiteral("TxEqFreq%1").arg(i + 1),
                   QString::number(kF[i]));
    }
    return out;
}

// D-104 / D-104+CPDR / D-104+EQ all share the same EQ shape; only
// TXEQEnabled and MicGain vary.
// EQ shape from Thetis database.cs:5935-5945 [v2.10.3.13] for D-104.
QHash<QString, QVariant> eqD104()
{
    QHash<QString, QVariant> out = eqAllZeros();
    out.insert(QStringLiteral("TXEQ1"), QStringLiteral("7"));   // database.cs:5936
    out.insert(QStringLiteral("TXEQ2"), QStringLiteral("3"));   // database.cs:5937
    out.insert(QStringLiteral("TXEQ3"), QStringLiteral("4"));   // database.cs:5938
    return out;
}

// EQ shape from Thetis database.cs:7997-8006 [v2.10.3.13] for PR781+EQ.
QHash<QString, QVariant> eqPr781Eq()
{
    QHash<QString, QVariant> out = eqAllZeros();
    out.insert(QStringLiteral("TXEQ1"), QStringLiteral("-6"));  // database.cs:7997
    out.insert(QStringLiteral("TXEQ2"), QStringLiteral("2"));   // database.cs:7998
    out.insert(QStringLiteral("TXEQ3"), QStringLiteral("8"));   // database.cs:7999
    return out;
}

// EQ shape from Thetis database.cs:8226-8235 [v2.10.3.13] for PR781+EQ+CPDR.
QHash<QString, QVariant> eqPr781EqCpdr()
{
    QHash<QString, QVariant> out = eqAllZeros();
    out.insert(QStringLiteral("TXEQ1"), QStringLiteral("-8"));  // database.cs:8226
    out.insert(QStringLiteral("TXEQ2"), QStringLiteral("3"));   // database.cs:8227
    out.insert(QStringLiteral("TXEQ3"), QStringLiteral("7"));   // database.cs:8228
    return out;
}

// EQ shape from Thetis database.cs:8455-8474 [v2.10.3.13] for SSB 2.8k CFC.
// SSB 3.0k / 3.3k / AM 10k CFC share this shape (only FilterLow/High differ
// in source, which we don't bundle).
QHash<QString, QVariant> eqSsbCfc()
{
    QHash<QString, QVariant> out;
    static const int kG[10] = {-9, -6, -4, -3, -2, -1, -1, -1, -2, -2};
    static const int kF[10] = {30, 70, 300, 500, 1000, 2000, 3000, 4000, 5000, 6000};
    for (int i = 0; i < 10; ++i) {
        out.insert(QStringLiteral("TXEQ%1").arg(i + 1),     QString::number(kG[i]));
        out.insert(QStringLiteral("TxEqFreq%1").arg(i + 1), QString::number(kF[i]));
    }
    return out;
}

// ── 3M-3a-ii Batch 4: CFC array helpers ─────────────────────────────────
// Helper: build a CFC override hash from per-band arrays.  The four
// "SSB *.* k CFC" + "AM 10k CFC" factory profiles each have full 30-cell
// CFC arrays that deviate from the defaults (CFCPreComp0..9 / CFCPostEqGain0..9
// / CFCEqFreq0..9).  Each helper takes the three 10-element rows in order
// and produces the corresponding override hash.  Cite line numbers passed
// in so the inline-tag preservation script can verify the cited Thetis
// source rows.
QHash<QString, QVariant> cfcArrays(const int (&pre)[10],
                                    const int (&post)[10],
                                    const int (&freq)[10])
{
    QHash<QString, QVariant> out;
    for (int i = 0; i < 10; ++i) {
        out.insert(QStringLiteral("CFCPreComp%1").arg(i),    QString::number(pre[i]));
        out.insert(QStringLiteral("CFCPostEqGain%1").arg(i), QString::number(post[i]));
        out.insert(QStringLiteral("CFCEqFreq%1").arg(i),     QString::number(freq[i]));
    }
    return out;
}

// Merge two override hashes (b takes priority over a).
QHash<QString, QVariant> mergeOverrides(QHash<QString, QVariant> a,
                                         const QHash<QString, QVariant>& b)
{
    for (auto it = b.constBegin(); it != b.constEnd(); ++it) {
        a.insert(it.key(), it.value());
    }
    return a;
}

const std::vector<FactoryProfile>& factoryProfiles()
{
    // ── Default DX (database.cs:4777-5000) ────────────────────────────
    // EQ off, all band gains 0, default freq grid, MicGain=5.
    // From Thetis database.cs:4785-4811 [v2.10.3.13] (TXEQEnabled..MicGain rows).
    // 3M-3a-ii: All CFC/CPDR/CESSB/PhRot values match defaults — no overrides
    // for those (CompanderLevel=2 at 4810, CESSB_On=false at 4919, CFC scalars
    // and arrays at 4954-4998 all match the Default row byte-for-byte).
    static const QHash<QString, QVariant> kDefaultDxOverrides = mergeOverrides(
        eqAllZeros(),
        {
            {QStringLiteral("FilterLow"),   QStringLiteral("200")},   // From Thetis database.cs:4778 [v2.10.3.13]
            {QStringLiteral("FilterHigh"),  QStringLiteral("3100")},  // From Thetis database.cs:4779 [v2.10.3.13]
            {QStringLiteral("TXEQEnabled"), QStringLiteral("False")},
            {QStringLiteral("TXEQPreamp"),  QStringLiteral("0")},
            {QStringLiteral("MicGain"),     QStringLiteral("5")},  // database.cs:4811
        });

    // ── Digi 1K@1500 (database.cs:5005-5231 // W4TME) ─────────────────
    // EQ off, narrow data filter, MicGain=5, Lev_On=false.
    // From Thetis database.cs:5017-5046 [v2.10.3.13].
    // 3M-3a-ii: CompanderLevel=0 (deviates from default 2).  CESSB + CFC
    // scalars + CFC arrays + PhRot all match defaults — no overrides for those.
    static const QHash<QString, QVariant> kDigi1500Overrides = mergeOverrides(
        eqAllZeros(),
        {
            {QStringLiteral("FilterLow"),      QStringLiteral("1000")},   // From Thetis database.cs:5010 [v2.10.3.13]
            {QStringLiteral("FilterHigh"),     QStringLiteral("2000")},   // From Thetis database.cs:5011 [v2.10.3.13]
            {QStringLiteral("TXEQEnabled"),    QStringLiteral("False")},
            {QStringLiteral("TXEQPreamp"),     QStringLiteral("0")},
            {QStringLiteral("MicGain"),        QStringLiteral("5")},      // database.cs:5043
            {QStringLiteral("Lev_On"),         QStringLiteral("False")},  // database.cs:5046
            {QStringLiteral("CompanderLevel"), QStringLiteral("0")},      // database.cs:5042
        });
    // ── Digi 1K@2210 (database.cs:5235-5461 // W4TME) ─────────────────
    // From Thetis database.cs:5247-5276 [v2.10.3.13].
    // 3M-3a-ii: CompanderLevel=0 (deviates from default 2).
    static const QHash<QString, QVariant> kDigi2210Overrides = mergeOverrides(
        eqAllZeros(),
        {
            {QStringLiteral("FilterLow"),      QStringLiteral("1710")},   // From Thetis database.cs:5240 [v2.10.3.13]
            {QStringLiteral("FilterHigh"),     QStringLiteral("2710")},   // From Thetis database.cs:5241 [v2.10.3.13]
            {QStringLiteral("TXEQEnabled"),    QStringLiteral("False")},
            {QStringLiteral("TXEQPreamp"),     QStringLiteral("0")},
            {QStringLiteral("MicGain"),        QStringLiteral("5")},      // database.cs:5273
            {QStringLiteral("Lev_On"),         QStringLiteral("False")},  // database.cs:5276
            {QStringLiteral("CompanderLevel"), QStringLiteral("0")},      // database.cs:5272
        });

    // ── AM (database.cs:5468-5690) ────────────────────────────────────
    // EQ off, default freq grid, MicGain=10.  Same EQ shape as Default DX.
    // From Thetis database.cs:5476-5502 [v2.10.3.13].
    // 3M-3a-ii: CompanderLevel=3 (deviates from default 2).
    static const QHash<QString, QVariant> kAmOverrides = mergeOverrides(
        eqAllZeros(),
        {
            {QStringLiteral("FilterLow"),      QStringLiteral("0")},     // From Thetis database.cs:5469 [v2.10.3.13]
            {QStringLiteral("FilterHigh"),     QStringLiteral("4000")},  // From Thetis database.cs:5470 [v2.10.3.13]
            {QStringLiteral("TXEQEnabled"),    QStringLiteral("False")},
            {QStringLiteral("TXEQPreamp"),     QStringLiteral("0")},
            {QStringLiteral("MicGain"),        QStringLiteral("10")},  // database.cs:5502
            {QStringLiteral("CompanderLevel"), QStringLiteral("3")},   // database.cs:5501
        });
    // ── Conventional (database.cs:5697-5919) ──────────────────────────
    // From Thetis database.cs:5705-5731 [v2.10.3.13].
    // 3M-3a-ii: CompanderLevel=3 (deviates from default 2).
    static const QHash<QString, QVariant> kConventionalOverrides = mergeOverrides(
        eqAllZeros(),
        {
            {QStringLiteral("FilterLow"),      QStringLiteral("100")},   // From Thetis database.cs:5698 [v2.10.3.13]
            {QStringLiteral("FilterHigh"),     QStringLiteral("3100")},  // From Thetis database.cs:5699 [v2.10.3.13]
            {QStringLiteral("TXEQEnabled"),    QStringLiteral("False")},
            {QStringLiteral("TXEQPreamp"),     QStringLiteral("0")},
            {QStringLiteral("MicGain"),        QStringLiteral("10")},  // database.cs:5731
            {QStringLiteral("CompanderLevel"), QStringLiteral("3")},   // database.cs:5730
        });

    // ── D-104 (database.cs:5926-6148) ─────────────────────────────────
    // Astatic D-104 carbon mic — preamp -6 dB, B1/B2/B3 boost.  MicGain=25.
    // From Thetis database.cs:5934-5960 [v2.10.3.13] (EQ shape via eqD104()).
    // 3M-3a-ii: CompanderLevel=5 (deviates from default 2).
    static const QHash<QString, QVariant> kD104Overrides = mergeOverrides(
        eqD104(),
        {
            {QStringLiteral("FilterLow"),      QStringLiteral("100")},   // From Thetis database.cs:5927 [v2.10.3.13]
            {QStringLiteral("FilterHigh"),     QStringLiteral("3500")},  // From Thetis database.cs:5928 [v2.10.3.13]
            {QStringLiteral("TXEQEnabled"),    QStringLiteral("False")},  // database.cs:5934
            {QStringLiteral("TXEQPreamp"),     QStringLiteral("-6")},     // database.cs:5935
            {QStringLiteral("MicGain"),        QStringLiteral("25")},     // database.cs:5960
            {QStringLiteral("CompanderLevel"), QStringLiteral("5")},      // database.cs:5959
        });
    // ── D-104+CPDR (database.cs:6155-6377) ────────────────────────────
    // Same EQ shape as D-104, MicGain=20, expects external Compander on.
    // From Thetis database.cs:6163-6189 [v2.10.3.13].
    // 3M-3a-ii: CompanderLevel=5 (deviates from default 2).
    static const QHash<QString, QVariant> kD104CpdrOverrides = mergeOverrides(
        eqD104(),
        {
            {QStringLiteral("FilterLow"),      QStringLiteral("100")},   // From Thetis database.cs:6156 [v2.10.3.13]
            {QStringLiteral("FilterHigh"),     QStringLiteral("3500")},  // From Thetis database.cs:6157 [v2.10.3.13]
            {QStringLiteral("TXEQEnabled"),    QStringLiteral("False")},  // database.cs:6163
            {QStringLiteral("TXEQPreamp"),     QStringLiteral("-6")},     // database.cs:6164
            {QStringLiteral("MicGain"),        QStringLiteral("20")},     // database.cs:6189
            {QStringLiteral("CompanderOn"),    QStringLiteral("True")},   // From Thetis database.cs:6212 [v2.10.3.15]
            {QStringLiteral("CompanderLevel"), QStringLiteral("5")},      // database.cs:6188
        });
    // ── D-104+EQ (database.cs:6384-6606) ──────────────────────────────
    // EQ ON, same shape as D-104, MicGain=20.
    // From Thetis database.cs:6392-6418 [v2.10.3.13].
    // 3M-3a-ii: CompanderLevel=5 (deviates from default 2).
    static const QHash<QString, QVariant> kD104EqOverrides = mergeOverrides(
        eqD104(),
        {
            {QStringLiteral("FilterLow"),      QStringLiteral("100")},   // From Thetis database.cs:6385 [v2.10.3.13]
            {QStringLiteral("FilterHigh"),     QStringLiteral("3500")},  // From Thetis database.cs:6386 [v2.10.3.13]
            {QStringLiteral("TXEQEnabled"),    QStringLiteral("True")},   // database.cs:6392
            {QStringLiteral("TXEQPreamp"),     QStringLiteral("-6")},     // database.cs:6393
            {QStringLiteral("MicGain"),        QStringLiteral("20")},     // database.cs:6418
            {QStringLiteral("CompanderLevel"), QStringLiteral("5")},      // database.cs:6417
        });

    // ── DX / Contest (database.cs:6613-6835) ──────────────────────────
    // EQ off, default freq grid, MicGain=10.
    // From Thetis database.cs:6621-6647 [v2.10.3.13].
    // 3M-3a-ii: CompanderLevel=3 (deviates from default 2).
    static const QHash<QString, QVariant> kDxContestOverrides = mergeOverrides(
        eqAllZeros(),
        {
            {QStringLiteral("FilterLow"),      QStringLiteral("250")},   // From Thetis database.cs:6614 [v2.10.3.13]
            {QStringLiteral("FilterHigh"),     QStringLiteral("3250")},  // From Thetis database.cs:6615 [v2.10.3.13]
            {QStringLiteral("TXEQEnabled"),    QStringLiteral("False")},
            {QStringLiteral("TXEQPreamp"),     QStringLiteral("0")},
            {QStringLiteral("MicGain"),        QStringLiteral("10")},  // database.cs:6647
            {QStringLiteral("CompanderLevel"), QStringLiteral("3")},   // database.cs:6646
        });
    // ── ESSB (database.cs:6842-7064) ──────────────────────────────────
    // EQ off, Leveler off (extended-SSB users typically run external comp).
    // From Thetis database.cs:6850-6879 [v2.10.3.13].
    // 3M-3a-ii: CompanderLevel=3 (deviates from default 2).
    static const QHash<QString, QVariant> kEssbOverrides = mergeOverrides(
        eqAllZeros(),
        {
            {QStringLiteral("FilterLow"),      QStringLiteral("50")},    // From Thetis database.cs:6843 [v2.10.3.13]
            {QStringLiteral("FilterHigh"),     QStringLiteral("3650")},  // From Thetis database.cs:6844 [v2.10.3.13]
            {QStringLiteral("TXEQEnabled"),    QStringLiteral("False")},
            {QStringLiteral("TXEQPreamp"),     QStringLiteral("0")},
            {QStringLiteral("MicGain"),        QStringLiteral("10")},     // database.cs:6876
            {QStringLiteral("Lev_On"),         QStringLiteral("False")},  // database.cs:6879
            {QStringLiteral("CompanderOn"),    QStringLiteral("True")},   // From Thetis database.cs:6908 [v2.10.3.15]
            {QStringLiteral("CompanderLevel"), QStringLiteral("3")},      // database.cs:6875
        });
    // ── HC4-5 (database.cs:7071-7293) ─────────────────────────────────
    // From Thetis database.cs:7079-7105 [v2.10.3.13].
    // 3M-3a-ii: CompanderLevel=5 (deviates from default 2).
    static const QHash<QString, QVariant> kHc45Overrides = mergeOverrides(
        eqAllZeros(),
        {
            {QStringLiteral("FilterLow"),      QStringLiteral("100")},   // From Thetis database.cs:7072 [v2.10.3.13]
            {QStringLiteral("FilterHigh"),     QStringLiteral("3100")},  // From Thetis database.cs:7073 [v2.10.3.13]
            {QStringLiteral("TXEQEnabled"),    QStringLiteral("False")},
            {QStringLiteral("TXEQPreamp"),     QStringLiteral("0")},
            {QStringLiteral("MicGain"),        QStringLiteral("10")},  // database.cs:7105
            {QStringLiteral("CompanderLevel"), QStringLiteral("5")},   // database.cs:7104
        });
    // ── HC4-5+CPDR (database.cs:7300-7522) ────────────────────────────
    // From Thetis database.cs:7308-7334 [v2.10.3.13].
    // 3M-3a-ii: CompanderLevel=5 (deviates from default 2).
    static const QHash<QString, QVariant> kHc45CpdrOverrides = mergeOverrides(
        eqAllZeros(),
        {
            {QStringLiteral("FilterLow"),      QStringLiteral("100")},   // From Thetis database.cs:7301 [v2.10.3.13]
            {QStringLiteral("FilterHigh"),     QStringLiteral("3100")},  // From Thetis database.cs:7302 [v2.10.3.13]
            {QStringLiteral("TXEQEnabled"),    QStringLiteral("False")},
            {QStringLiteral("TXEQPreamp"),     QStringLiteral("0")},
            {QStringLiteral("MicGain"),        QStringLiteral("10")},  // database.cs:7334
            {QStringLiteral("CompanderOn"),    QStringLiteral("True")},   // From Thetis database.cs:7372 [v2.10.3.15]
            {QStringLiteral("CompanderLevel"), QStringLiteral("5")},   // database.cs:7333
        });
    // ── PR40+W2IHY (database.cs:7529-7751) ────────────────────────────
    // From Thetis database.cs:7537-7563 [v2.10.3.13].
    // 3M-3a-ii: CompanderLevel=3 (deviates from default 2).
    static const QHash<QString, QVariant> kPr40W2ihyOverrides = mergeOverrides(
        eqAllZeros(),
        {
            {QStringLiteral("FilterLow"),      QStringLiteral("50")},    // From Thetis database.cs:7530 [v2.10.3.13]
            {QStringLiteral("FilterHigh"),     QStringLiteral("3650")},  // From Thetis database.cs:7531 [v2.10.3.13]
            {QStringLiteral("TXEQEnabled"),    QStringLiteral("False")},
            {QStringLiteral("TXEQPreamp"),     QStringLiteral("0")},
            {QStringLiteral("MicGain"),        QStringLiteral("10")},  // database.cs:7563
            {QStringLiteral("CompanderLevel"), QStringLiteral("3")},   // database.cs:7562
        });
    // ── PR40+W2IHY+CPDR (database.cs:7758-7980) ───────────────────────
    // From Thetis database.cs:7766-7792 [v2.10.3.13].
    // 3M-3a-ii: CompanderLevel=3 (deviates from default 2).
    static const QHash<QString, QVariant> kPr40W2ihyCpdrOverrides = mergeOverrides(
        eqAllZeros(),
        {
            {QStringLiteral("FilterLow"),      QStringLiteral("50")},    // From Thetis database.cs:7759 [v2.10.3.13]
            {QStringLiteral("FilterHigh"),     QStringLiteral("3650")},  // From Thetis database.cs:7760 [v2.10.3.13]
            {QStringLiteral("TXEQEnabled"),    QStringLiteral("False")},
            {QStringLiteral("TXEQPreamp"),     QStringLiteral("0")},
            {QStringLiteral("MicGain"),        QStringLiteral("10")},  // database.cs:7792
            {QStringLiteral("CompanderOn"),    QStringLiteral("True")},   // From Thetis database.cs:7836 [v2.10.3.15]
            {QStringLiteral("CompanderLevel"), QStringLiteral("3")},   // database.cs:7791
        });

    // ── PR781+EQ (database.cs:7987-8209) ──────────────────────────────
    // Heil PR-781 dynamic mic — EQ on, preamp -11 dB, B1=-6, B2=+2, B3=+8
    // (broadcast-style bass-cut + presence-peak).  MicGain=12.
    // From Thetis database.cs:7995-8021 [v2.10.3.13] (EQ shape via eqPr781Eq()).
    // 3M-3a-ii: CompanderLevel=3 (deviates from default 2).
    static const QHash<QString, QVariant> kPr781EqOverrides = mergeOverrides(
        eqPr781Eq(),
        {
            {QStringLiteral("FilterLow"),      QStringLiteral("100")},   // From Thetis database.cs:7988 [v2.10.3.13]
            {QStringLiteral("FilterHigh"),     QStringLiteral("3200")},  // From Thetis database.cs:7989 [v2.10.3.13]
            {QStringLiteral("TXEQEnabled"),    QStringLiteral("True")},   // database.cs:7995
            {QStringLiteral("TXEQPreamp"),     QStringLiteral("-11")},    // database.cs:7996
            {QStringLiteral("MicGain"),        QStringLiteral("12")},     // database.cs:8021
            {QStringLiteral("CompanderLevel"), QStringLiteral("3")},      // database.cs:8020
        });
    // ── PR781+EQ+CPDR (database.cs:8216-8438) ─────────────────────────
    // PR-781 EQ tuned for use with external Compander.
    // From Thetis database.cs:8224-8250 [v2.10.3.13].
    // 3M-3a-ii: CompanderLevel=2 matches default — no CPDR override.  All other
    // CFC/CESSB/PhRot values match defaults — no overrides for those.
    static const QHash<QString, QVariant> kPr781EqCpdrOverrides = mergeOverrides(
        eqPr781EqCpdr(),
        {
            {QStringLiteral("CompanderOn"),    QStringLiteral("True")},   // From Thetis database.cs:8300 [v2.10.3.15]
            {QStringLiteral("FilterLow"),   QStringLiteral("100")},   // From Thetis database.cs:8217 [v2.10.3.13]
            {QStringLiteral("FilterHigh"),  QStringLiteral("3200")},  // From Thetis database.cs:8218 [v2.10.3.13]
            {QStringLiteral("TXEQEnabled"), QStringLiteral("True")},   // database.cs:8224
            {QStringLiteral("TXEQPreamp"),  QStringLiteral("-9")},     // database.cs:8225
            {QStringLiteral("MicGain"),     QStringLiteral("10")},     // database.cs:8250
        });

    // ── SSB 2.8k CFC (database.cs:8445-8667) ──────────────────────────
    // CFC-tuned EQ — preamp +4 dB, gentle bell shape across upper bands,
    // custom freq grid (30/70/300/500/1k/2k/3k/4k/5k/6k Hz).  EQ shape
    // delivered via eqSsbCfc(), which encodes the full 10-band shape +
    // the custom freq grid byte-for-byte from database.cs:8455-8474.
    // 3M-3a-ii: full CFC override block — CFCEnabled+CFCPostEqEnabled true,
    // CFCPreComp=6, CFCPostEqGain=-6, full CFC arrays from database.cs:8632-8663,
    // CompanderLevel=1.  PhRot and CESSB match defaults.
    static const int kSsb28PreComp[10]  = { 5, 5, 5, 4, 5, 6, 7, 8, 9, 9 };       // database.cs:8632-8641
    static const int kSsb28PostEq[10]   = {-7,-7,-8,-8,-8,-7,-5,-4,-4,-5 };       // database.cs:8643-8652
    static const int kSsb28EqFreq[10]   = { 100, 150, 300, 500, 750, 1250, 1750, 2000, 2600, 2900 }; // database.cs:8654-8663
    static const QHash<QString, QVariant> kSsb28CfcOverrides = mergeOverrides(
        mergeOverrides(eqSsbCfc(),
                       cfcArrays(kSsb28PreComp, kSsb28PostEq, kSsb28EqFreq)),
        {
            {QStringLiteral("FilterLow"),         QStringLiteral("100")},   // From Thetis database.cs:8446 [v2.10.3.13]
            {QStringLiteral("FilterHigh"),        QStringLiteral("2900")},  // From Thetis database.cs:8447 [v2.10.3.13]
            {QStringLiteral("TXEQEnabled"),       QStringLiteral("True")},  // database.cs:8453
            {QStringLiteral("TXEQPreamp"),        QStringLiteral("4")},     // database.cs:8454
            {QStringLiteral("MicGain"),           QStringLiteral("10")},    // database.cs:8479
            {QStringLiteral("CompanderLevel"),    QStringLiteral("1")},     // database.cs:8478
            {QStringLiteral("CFCEnabled"),        QStringLiteral("True")},  // database.cs:8621
            {QStringLiteral("CFCPostEqEnabled"),  QStringLiteral("True")},  // database.cs:8622
            {QStringLiteral("CFCPreComp"),        QStringLiteral("6")},     // database.cs:8629
            {QStringLiteral("CFCPostEqGain"),     QStringLiteral("-6")},    // database.cs:8630
        });
    // ── SSB 3.0k CFC (database.cs:8674-8896) ──────────────────────────
    // Identical EQ shape to SSB 2.8k CFC; different CFC arrays + CFCPostEqGain.
    // From Thetis database.cs:8861-8892 [v2.10.3.13].
    static const int kSsb30PreComp[10]  = { 6, 6, 5, 4, 5, 6, 7, 8, 9, 9 };       // database.cs:8861-8870
    static const int kSsb30PostEq[10]   = {-4,-5,-7,-8,-8,-7,-4,-2,-1,-1 };       // database.cs:8872-8881
    static const int kSsb30EqFreq[10]   = { 100, 150, 300, 500, 750, 1250, 1750, 2000, 2600, 3100 }; // database.cs:8883-8892
    static const QHash<QString, QVariant> kSsb30CfcOverrides = mergeOverrides(
        mergeOverrides(eqSsbCfc(),
                       cfcArrays(kSsb30PreComp, kSsb30PostEq, kSsb30EqFreq)),
        {
            {QStringLiteral("FilterLow"),         QStringLiteral("100")},   // From Thetis database.cs:8675 [v2.10.3.13]
            {QStringLiteral("FilterHigh"),        QStringLiteral("3100")},  // From Thetis database.cs:8676 [v2.10.3.13]
            {QStringLiteral("TXEQEnabled"),       QStringLiteral("True")},  // database.cs:8682 (mirror of 28k)
            {QStringLiteral("TXEQPreamp"),        QStringLiteral("4")},     // database.cs:8683
            {QStringLiteral("MicGain"),           QStringLiteral("10")},    // database.cs:8708
            {QStringLiteral("CompanderLevel"),    QStringLiteral("1")},     // database.cs:8707
            {QStringLiteral("CFCEnabled"),        QStringLiteral("True")},  // database.cs:8850
            {QStringLiteral("CFCPostEqEnabled"),  QStringLiteral("True")},  // database.cs:8851
            {QStringLiteral("CFCPreComp"),        QStringLiteral("6")},     // database.cs:8858
            {QStringLiteral("CFCPostEqGain"),     QStringLiteral("-7")},    // database.cs:8859
        });
    // ── SSB 3.3k CFC (database.cs:8903-9125) ──────────────────────────
    // From Thetis database.cs:9090-9121 [v2.10.3.13].
    static const int kSsb33PreComp[10]  = { 4, 4, 3, 3, 4, 5, 6, 7, 8, 8 };       // database.cs:9090-9099
    static const int kSsb33PostEq[10]   = {-6,-6,-7,-8,-8,-7,-5,-5,-4,-5 };       // database.cs:9101-9110
    static const int kSsb33EqFreq[10]   = { 50, 150, 300, 500, 750, 1250, 1750, 2000, 2600, 3350 };  // database.cs:9112-9121
    static const QHash<QString, QVariant> kSsb33CfcOverrides = mergeOverrides(
        mergeOverrides(eqSsbCfc(),
                       cfcArrays(kSsb33PreComp, kSsb33PostEq, kSsb33EqFreq)),
        {
            {QStringLiteral("FilterLow"),         QStringLiteral("50")},    // From Thetis database.cs:8904 [v2.10.3.13]
            {QStringLiteral("FilterHigh"),        QStringLiteral("3350")},  // From Thetis database.cs:8905 [v2.10.3.13]
            {QStringLiteral("TXEQEnabled"),       QStringLiteral("True")},  // database.cs:8911
            {QStringLiteral("TXEQPreamp"),        QStringLiteral("4")},     // database.cs:8912
            {QStringLiteral("MicGain"),           QStringLiteral("10")},    // database.cs:8937
            {QStringLiteral("CompanderLevel"),    QStringLiteral("1")},     // database.cs:8936
            {QStringLiteral("CFCEnabled"),        QStringLiteral("True")},  // database.cs:9079
            {QStringLiteral("CFCPostEqEnabled"),  QStringLiteral("True")},  // database.cs:9080
            {QStringLiteral("CFCPreComp"),        QStringLiteral("7")},     // database.cs:9087
            {QStringLiteral("CFCPostEqGain"),     QStringLiteral("-6")},    // database.cs:9088
        });
    // ── AM 10k CFC (database.cs:9132-9354) ────────────────────────────
    // Same EQ shape as SSB CFC profiles, used for AM with CFC.
    // CFCPhaseRotatorStages=9 here (deviates from default 8) — see
    // database.cs:9314 [v2.10.3.13].  Full CFC arrays from database.cs:9319-9350.
    static const int kAm10kPreComp[10]  = { 6, 5, 4, 4, 4, 5, 6, 7, 7, 7 };        // database.cs:9319-9328
    static const int kAm10kPostEq[10]   = { 0,-1,-2,-3,-3,-2,-1, 0, 1, 1 };        // database.cs:9330-9339
    static const int kAm10kEqFreq[10]   = { 0, 70, 250, 500, 1000, 1500, 2000, 3000, 4000, 5000 };   // database.cs:9341-9350
    static const QHash<QString, QVariant> kAm10kCfcOverrides = mergeOverrides(
        mergeOverrides(eqSsbCfc(),
                       cfcArrays(kAm10kPreComp, kAm10kPostEq, kAm10kEqFreq)),
        {
            {QStringLiteral("FilterLow"),           QStringLiteral("0")},     // From Thetis database.cs:9133 [v2.10.3.13]
            {QStringLiteral("FilterHigh"),          QStringLiteral("5000")},  // From Thetis database.cs:9134 [v2.10.3.13]
            {QStringLiteral("TXEQEnabled"),         QStringLiteral("True")},  // database.cs:9140
            {QStringLiteral("TXEQPreamp"),          QStringLiteral("4")},     // database.cs:9141
            {QStringLiteral("MicGain"),             QStringLiteral("10")},    // database.cs:9166
            {QStringLiteral("CompanderLevel"),      QStringLiteral("1")},     // database.cs:9165
            {QStringLiteral("CFCEnabled"),          QStringLiteral("True")},  // database.cs:9308
            {QStringLiteral("CFCPostEqEnabled"),    QStringLiteral("True")},  // database.cs:9309
            {QStringLiteral("CFCPhaseRotatorStages"), QStringLiteral("9")},   // database.cs:9314
            {QStringLiteral("CFCPreComp"),          QStringLiteral("6")},     // database.cs:9316
            {QStringLiteral("CFCPostEqGain"),       QStringLiteral("-8")},    // database.cs:9317
        });

    // ── Phase 3R Task K1: "RADE" NereusSDR-native preset ──────────────
    // RADE is the NereusSDR-native digital voice mode driven by the
    // vendored RADE neural codec (third_party/rade, wired up across
    // Phase 3R Tasks I1-J4).  Because RADE bypasses the WDSP USB/LSB
    // modulator, most of the TXA chain (CFC / CESSB / Phase Rotator /
    // ALC) is inactive on the wire.  This preset encodes that bypass
    // philosophy:
    //   * EQ off, all 10 bands flat at 0 dB.
    //   * Leveler ON at the same Lev_MaxGain=15 dB / Lev_Decay=100 ms
    //     defaultProfileValues() ships (closest NereusSDR equivalent
    //     to freedv-gui's WebRTC AGC -9 dBFS / 5 ms attack / 100 ms
    //     release; see Phase 3R K1 plan for the rationale).
    //   * ALC OFF (ALC_MaximumGain=0): RADE skips the USB/LSB
    //     modulator so the ALC envelope follower has nothing to ride.
    //   * CFC / CESSB / Phase Rotator: all off (already off by
    //     defaultProfileValues, listed here for documentation).
    //
    // NereusSDR-native; no Thetis equivalent (RADE was not a Thetis
    // mode).  Leveler / ALC bypass philosophy sourced from freedv-gui
    // src/pipeline/RADETransmitStep.cpp [@77e793a].
    static const QHash<QString, QVariant> kRadeOverrides = mergeOverrides(
        eqAllZeros(),
        {
            {QStringLiteral("TXEQEnabled"),    QStringLiteral("False")},
            {QStringLiteral("TXEQPreamp"),     QStringLiteral("0")},
            {QStringLiteral("ALC_MaximumGain"), QStringLiteral("0")},
            // Phase 3R K-bench: bench feedback — Lev_MaxGain=15 dB and
            // Lev_Decay=100 ms (defaultProfileValues' WebRTC-AGC-derived
            // values) cause audible AGC pumping on RADE TX. RADE's modem
            // wants nearly-constant amplitude; aggressive AGC distorts
            // the modem characteristics. Override to gentler defaults:
            //   Lev_MaxGain = 6 dB   — modest boost ceiling
            //   Lev_Decay   = 300 ms — slower release, less pumping
            {QStringLiteral("Lev_MaxGain"),    QStringLiteral("6")},
            {QStringLiteral("Lev_Decay"),      QStringLiteral("300")},
            // Leveler stays on (Lev_On=True from defaults). CFC / CESSB
            // / PhRot left at defaultProfileValues() (all false) so this
            // override table stays compact.
        });

    static const std::vector<FactoryProfile> kProfiles = {
        // Default DX always ships (Thetis seeds it unconditionally —
        // database.cs:241 calls AddTXProfileTable("TXProfileDef", true)
        // which writes both Default + Default DX into the active table).
        {QStringLiteral("Default DX"),        kDefaultDxOverrides},
        {QStringLiteral("Digi 1K@1500"),      kDigi1500Overrides},
        {QStringLiteral("Digi 1K@2210"),      kDigi2210Overrides},
        {QStringLiteral("AM"),                kAmOverrides},
        {QStringLiteral("Conventional"),      kConventionalOverrides},
        {QStringLiteral("D-104"),             kD104Overrides},
        {QStringLiteral("D-104+CPDR"),        kD104CpdrOverrides},
        {QStringLiteral("D-104+EQ"),          kD104EqOverrides},
        {QStringLiteral("DX / Contest"),      kDxContestOverrides},
        {QStringLiteral("ESSB"),              kEssbOverrides},
        {QStringLiteral("HC4-5"),             kHc45Overrides},
        {QStringLiteral("HC4-5+CPDR"),        kHc45CpdrOverrides},
        {QStringLiteral("PR40+W2IHY"),        kPr40W2ihyOverrides},
        {QStringLiteral("PR40+W2IHY+CPDR"),   kPr40W2ihyCpdrOverrides},
        {QStringLiteral("PR781+EQ"),          kPr781EqOverrides},
        {QStringLiteral("PR781+EQ+CPDR"),     kPr781EqCpdrOverrides},
        {QStringLiteral("SSB 2.8k CFC"),      kSsb28CfcOverrides},
        {QStringLiteral("SSB 3.0k CFC"),      kSsb30CfcOverrides},
        {QStringLiteral("SSB 3.3k CFC"),      kSsb33CfcOverrides},
        {QStringLiteral("AM 10k CFC"),        kAm10kCfcOverrides},
        // Phase 3R Task K1: NereusSDR-native RADE preset (TXA chain bypass).
        {QStringLiteral("RADE"),              kRadeOverrides},
    };
    return kProfiles;
}

} // anonymous namespace

// ---------------------------------------------------------------------------
// MicProfileManager
// ---------------------------------------------------------------------------

MicProfileManager::MicProfileManager(QObject* parent)
    : QObject(parent)
{
}

MicProfileManager::~MicProfileManager() = default;

void MicProfileManager::setMacAddress(const QString& mac)
{
    // R-R3-49 (parity Task 3): a mirror keeps no profiles on this computer.
    if (isStationMirror() || m_mac == mac) {
        return;
    }
    m_mac = mac;
    // Existing banks are ready through the getters as soon as the scope changes.
    // Notify applets created before connect without applying the saved profile.
    if (!readManifest().isEmpty()) {
        emit profileListChanged();
    }
}

QStringList MicProfileManager::readManifest() const
{
    if (m_mac.isEmpty()) {
        return {};
    }
    const QString raw = AppSettings::instance().value(manifestKey(m_mac)).toString();
    if (raw.isEmpty()) {
        return {};
    }
    QStringList names = raw.split(QLatin1Char(','), Qt::SkipEmptyParts);
    names.removeDuplicates();
    return names;
}

void MicProfileManager::writeManifest(const QStringList& names)
{
    if (m_mac.isEmpty()) {
        return;
    }
    AppSettings::instance().setValue(manifestKey(m_mac),
                                     names.join(QLatin1Char(',')));
}

QString MicProfileManager::readActiveKey() const
{
    if (m_mac.isEmpty()) {
        return {};
    }
    return AppSettings::instance().value(activeKey(m_mac)).toString();
}

void MicProfileManager::writeActiveKey(const QString& name)
{
    if (m_mac.isEmpty()) {
        return;
    }
    AppSettings::instance().setValue(activeKey(m_mac), name);
}

void MicProfileManager::load()
{
    if (isStationMirror() || m_mac.isEmpty()) {
        return;
    }

    QStringList names = readManifest();
    if (names.isEmpty()) {
        // F.5 + 3M-3a-i Batch 4 (Task A.2): first-launch seed.
        // Write "Default" (with the live-field defaults from
        // defaultProfileValues()) PLUS the 21 Thetis factory profiles
        // ported from database.cs:AddTXProfileTable [v2.10.3.13].
        // Each factory profile is built by overlaying its per-profile
        // overrides on top of the base defaults — this mirrors the
        // way Thetis itself ships the "TXProfileDef" table at
        // database.cs:241 (bIndcludeExtraProfiles=true).
        const QHash<QString, QVariant> defaults = defaultProfileValues();
        writeProfileKeys(QStringLiteral("Default"), defaults);
        names = QStringList{QStringLiteral("Default")};

        for (const FactoryProfile& fp : factoryProfiles()) {
            QHash<QString, QVariant> merged = defaults;
            for (auto it = fp.overrides.constBegin();
                 it != fp.overrides.constEnd(); ++it) {
                merged.insert(it.key(), it.value());
            }
            writeProfileKeys(fp.name, merged);
            names.append(fp.name);
        }

        writeManifest(names);
        // Active defaults to "Default" on first launch — factory
        // profiles are present but not selected, so existing-user
        // first-run behaviour is unchanged.
        writeActiveKey(QStringLiteral("Default"));
        emit profileListChanged();
    }
    // No emit on subsequent loads — the manifest already exists.
}

QStringList MicProfileManager::profileNames() const
{
    if (isStationMirror()) {
        return m_stationNames;  // the Core's, in its order
    }
    QStringList names = readManifest();
    std::sort(names.begin(), names.end());
    return names;
}

QString MicProfileManager::activeProfileName() const
{
    if (isStationMirror()) {
        return m_stationActive;
    }
    const QString active = readActiveKey();
    if (active.isEmpty()) {
        return QStringLiteral("Default");
    }
    return active;
}

void MicProfileManager::writeProfileKeys(const QString& name,
                                         const QHash<QString, QVariant>& values)
{
    if (m_mac.isEmpty()) {
        return;
    }
    auto& s = AppSettings::instance();
    for (auto it = values.constBegin(); it != values.constEnd(); ++it) {
        s.setValue(profileFieldKey(m_mac, name, it.key()),
                   it.value().toString());
    }
}

QHash<QString, QVariant> MicProfileManager::readStoredProfile(const QString& mac,
                                                             const QString& name)
{
    QHash<QString, QVariant> out;
    if (mac.isEmpty() || name.isEmpty()) {
        return out;
    }
    auto& s = AppSettings::instance();
    for (const QString& key : liveKeyList()) {
        const QString full = profileFieldKey(mac, name, key);
        if (s.contains(full)) {
            out.insert(key, s.value(full));
        }
    }
    return out;
}

QHash<QString, QVariant> MicProfileManager::readProfileKeys(const QString& name) const
{
    return readStoredProfile(m_mac, name);
}

QString MicProfileManager::normalizedProfileName(QString name)
{
    name = name.trimmed();
    name.replace(QLatin1Char(','), QLatin1Char('_'));
    return name;
}

namespace {

// Every key of the profile comes back from the settings file as itself. All
// are checked, as the last characters of the name meet the "/" and the
// setting after it. A remote window does not know the Core's radio address,
// and one hexadecimal address reads as another.
bool profileNameSurvivesFile(const QString& name)
{
    const QString anyRadio = QStringLiteral("00:00:00:00:00:00");
    const QStringList& fields = liveKeyList();
    return std::all_of(fields.cbegin(), fields.cend(), [&](const QString& field) {
        return AppSettings::keySurvivesFile(profileFieldKey(anyRadio, name, field));
    });
}

} // namespace

QString MicProfileManager::profileNameRefusal(const QString& name)
{
    if (name.trimmed().isEmpty()) {
        return QStringLiteral("Give the transmit profile a name.");
    }
    // The words carry kMaxProfileNameLength.
    static_assert(kMaxProfileNameLength == 64);
    if (name.size() > kMaxProfileNameLength) {
        return QStringLiteral("Use a transmit profile name of 64 characters or fewer.");
    }
    // A name is part of every key of its profile (hardware/<mac>/tx/
    // profile/<name>/...), and is shown in every profile list.
    for (qsizetype i = 0; i < name.size(); ++i) {
        const QChar c = name.at(i);
        char32_t point = c.unicode();
        if (c.isHighSurrogate() && i + 1 < name.size() && name.at(i + 1).isLowSurrogate()) {
            point = QChar::surrogateToUcs4(c, name.at(i + 1));
            ++i;
        } else if (c.isSurrogate()) {
            return QStringLiteral("Use a transmit profile name without tabs, line breaks "
                                  "or other control characters.");
        }
        if (QChar::category(point) == QChar::Other_Control || QChar::isNonCharacter(point)) {
            return QStringLiteral("Use a transmit profile name without tabs, line breaks "
                                  "or other control characters.");
        }
    }
    // The settings file spells characters a key cannot hold as words
    // between two double underscores (__plus__; AppSettings encodeXmlKey),
    // and reads any such word back as its character, "plan c" among them. A
    // name whose keys would not come back would lose its profile.
    if (!profileNameSurvivesFile(name)) {
        return QStringLiteral("The settings file cannot keep this transmit profile name. "
                              "Use a different name.");
    }
    return {};
}

const QStringList& MicProfileManager::radioWiringKeys()
{
    // How this radio is wired, not how a voice sounds: the mic jack (XLR,
    // tip/ring), PTT, bias, the line input, the user digital outputs and
    // the mic source. A profile file from another station must not change
    // them (maintainer's delegate, PR 809 review, 2026-11-22).
    static const QStringList kKeys{
        QStringLiteral("Mic_XLR"),
        QStringLiteral("Line_Input_On"),
        QStringLiteral("Mic_TipRing"),
        QStringLiteral("Mic_Bias"),
        QStringLiteral("Mic_PTT_Disabled"),
        QStringLiteral("Mic_UserDigOut"),
        QStringLiteral("Mic_Source"),
    };
    return kKeys;
}

QHash<QString, QVariant> MicProfileManager::portableValues(const QHash<QString, QVariant>& values)
{
    QHash<QString, QVariant> out = values;
    for (const QString& key : radioWiringKeys()) {
        out.remove(key);
    }
    return out;
}

QStringList MicProfileManager::unknownProfileKeys(const QHash<QString, QVariant>& values)
{
    QStringList out;
    const QStringList& known = liveKeyList();
    for (auto it = values.constBegin(); it != values.constEnd(); ++it) {
        if (!known.contains(it.key())) {
            out.append(it.key());
        }
    }
    out.sort();
    return out;
}

namespace {

// The import checks (importValuesRefusal). A key checked by a TransmitModel
// property is refused with that property's own words
// (TransmitModel::settingRangeRefusal, as the link refuses it).
enum class ImportCheck { Switch, Property, Whole, Real };

struct ImportKeyCheck {
    const char* key;
    ImportCheck check;
    const char* property;  // ImportCheck::Property
    const char* label;     // ImportCheck::Switch
};

// TX Profile page's TX Filter spin boxes (TxProfileSetupPage.cpp buildUi):
// low 0 to 5000 Hz, high 200 to 10000 Hz. NereusSDR-original.
constexpr int kImportFilterLowHzMin = 0;
constexpr int kImportFilterLowHzMax = 5000;
constexpr int kImportFilterHighHzMin = 200;
constexpr int kImportFilterHighHzMax = 10000;
// TransmitModel::setLineInGain's clamp, 0 to 31.
constexpr int kImportLineInGainMin = 0;
constexpr int kImportLineInGainMax = 31;

const QList<ImportKeyCheck>& importKeyChecks()
{
    static const QList<ImportKeyCheck> kChecks{
        {"MicGain", ImportCheck::Property, "micGainDb", nullptr},
        {"Mic_Input_Boost", ImportCheck::Switch, nullptr, "mic boost"},
        {"Line_Input_Level", ImportCheck::Property, "lineInBoost", nullptr},
        {"Mic_LineInGain", ImportCheck::Whole, nullptr, nullptr},
        {"Dexp_Threshold", ImportCheck::Property, "voxThresholdDb", nullptr},
        {"VOX_GainScalar", ImportCheck::Real, nullptr, nullptr},
        {"VOX_HangTime", ImportCheck::Property, "voxHangTimeMs", nullptr},
        {"AntiVox_Gain", ImportCheck::Property, "antiVoxGainDb", nullptr},
        {"MonitorVolume", ImportCheck::Property, "monitorVolume", nullptr},
        {"TXEQEnabled", ImportCheck::Switch, nullptr, "TX EQ"},
        {"TXEQPreamp", ImportCheck::Property, "txEqPreamp", nullptr},
        {"TXParaEQData", ImportCheck::Property, "txEqParaEqData", nullptr},
        {"EQUseLegacy", ImportCheck::Switch, nullptr, "Legacy EQ"},
        {"Lev_On", ImportCheck::Switch, nullptr, "leveler"},
        {"Lev_MaxGain", ImportCheck::Property, "txLevelerMaxGain", nullptr},
        {"Lev_Decay", ImportCheck::Property, "txLevelerDecay", nullptr},
        {"ALC_MaximumGain", ImportCheck::Property, "txAlcMaxGain", nullptr},
        {"ALC_Decay", ImportCheck::Property, "txAlcDecay", nullptr},
        {"CFCPhaseRotatorEnabled", ImportCheck::Switch, nullptr, "phase rotator"},
        {"CFCPhaseReverseEnabled", ImportCheck::Switch, nullptr, "phase reverse"},
        {"CFCPhaseRotatorFreq", ImportCheck::Property, "phaseRotatorFreqHz", nullptr},
        {"CFCPhaseRotatorStages", ImportCheck::Property, "phaseRotatorStages", nullptr},
        {"CFCEnabled", ImportCheck::Switch, nullptr, "CFC"},
        {"CFCPostEqEnabled", ImportCheck::Switch, nullptr, "CFC post-EQ"},
        {"CFCPreComp", ImportCheck::Property, "cfcPrecompDb", nullptr},
        {"CFCPostEqGain", ImportCheck::Property, "cfcPostEqGainDb", nullptr},
        {"CFCParaEQData", ImportCheck::Property, "cfcParaEqData", nullptr},
        {"CompanderOn", ImportCheck::Switch, nullptr, "PROC"},
        {"CompanderLevel", ImportCheck::Property, "cpdrLevelDb", nullptr},
        {"AM_Carrier_Level", ImportCheck::Property, "amCarrierLevel", nullptr},
        {"CESSB_On", ImportCheck::Switch, nullptr, "CESSB"},
        {"DEXP_Enabled", ImportCheck::Switch, nullptr, "DEXP"},
        {"DEXP_DetectorTauMs", ImportCheck::Property, "dexpDetectorTauMs", nullptr},
        {"DEXP_AttackTimeMs", ImportCheck::Property, "dexpAttackTimeMs", nullptr},
        {"DEXP_ReleaseTimeMs", ImportCheck::Property, "dexpReleaseTimeMs", nullptr},
        {"DEXP_ExpansionRatioDb", ImportCheck::Property, "dexpExpansionRatioDb", nullptr},
        {"DEXP_HysteresisRatioDb", ImportCheck::Property, "dexpHysteresisRatioDb", nullptr},
        {"DEXP_LookAheadEnabled", ImportCheck::Switch, nullptr, "DEXP look-ahead"},
        {"DEXP_LookAheadMs", ImportCheck::Property, "dexpLookAheadMs", nullptr},
        {"DEXP_LowCutHz", ImportCheck::Property, "dexpLowCutHz", nullptr},
        {"DEXP_HighCutHz", ImportCheck::Property, "dexpHighCutHz", nullptr},
        {"DEXP_SideChannelFilterEnabled", ImportCheck::Switch, nullptr, "VOX trigger filter"},
    };
    return kChecks;
}

// The ten-band keys, checked whole as the link checks the band arrays.
struct ImportBandCheck {
    const char* keyFormat;  // %1 is the band number
    int first;              // 1 for TXEQ1..10, 0 for CFC*0..9
    const char* property;
};

const QList<ImportBandCheck>& importBandChecks()
{
    static const QList<ImportBandCheck> kChecks{
        {"TXEQ%1", 1, "txEqBandsJson"},
        {"TxEqFreq%1", 1, "txEqFreqsJson"},
        {"CFCPreComp%1", 0, "cfcCompressionJson"},
        {"CFCPostEqGain%1", 0, "cfcPostEqBandGainJson"},
        {"CFCEqFreq%1", 0, "cfcEqFreqJson"},
    };
    return kChecks;
}

bool wholeNumberIn(const QString& text, int lo, int hi)
{
    bool ok = false;
    const int v = text.toInt(&ok);
    return ok && v >= lo && v <= hi;
}

} // namespace

QString MicProfileManager::importValuesRefusal(const QHash<QString, QVariant>& values)
{
    // A fresh model: its range words, and no saved curve of its own for
    // the CFC band checks to compare against.
    const TransmitModel ranges;
    const QHash<QString, QVariant> defaults = defaultProfileValues();
    const auto text = [&](const QString& key) {
        const auto it = values.constFind(key);
        return it != values.constEnd() ? it.value().toString() : defaults.value(key).toString();
    };
    for (const ImportKeyCheck& check : importKeyChecks()) {
        const QString key = QString::fromLatin1(check.key);
        if (!values.contains(key)) {
            continue;
        }
        const QString value = values.value(key).toString();
        switch (check.check) {
        case ImportCheck::Switch:
            if (value != QLatin1String("True") && value != QLatin1String("False")) {
                const QString label = QString::fromLatin1(check.label);
                return QStringLiteral("The transmit profile's %1 setting is not on or off.")
                    .arg(label);
            }
            break;
        case ImportCheck::Property: {
            const QString range = ranges.settingRangeRefusal(QByteArray(check.property), value);
            if (!range.isEmpty()) {
                return range;
            }
            break;
        }
        case ImportCheck::Whole:
            // The words carry kImportLineInGainMin and kImportLineInGainMax.
            if (!wholeNumberIn(value, kImportLineInGainMin, kImportLineInGainMax)) {
                return QStringLiteral("Choose a line in gain step from 0 to 31.");
            }
            break;
        case ImportCheck::Real: {
            bool ok = false;
            const double v = value.toDouble(&ok);
            // The words carry TransmitModel::kVoxGainScalarMin and Max.
            if (!ok || !std::isfinite(v)
                || v < static_cast<double>(TransmitModel::kVoxGainScalarMin)
                || v > static_cast<double>(TransmitModel::kVoxGainScalarMax)) {
                return QStringLiteral("Choose a VOX gain from 0 to 100.");
            }
            break;
        }
        }
    }
    for (const ImportBandCheck& band : importBandChecks()) {
        bool present = false;
        QJsonArray array;
        for (int i = 0; i < 10; ++i) {
            const QString key = QString::fromLatin1(band.keyFormat).arg(band.first + i);
            present = present || values.contains(key);
            bool ok = false;
            const int v = text(key).toInt(&ok);
            if (!ok) {
                // Not a whole number: the band array's own words refuse it.
                array.append(QStringLiteral("x"));
            } else {
                array.append(v);
            }
        }
        if (!present) {
            continue;
        }
        const QString json = QString::fromUtf8(QJsonDocument(array).toJson(QJsonDocument::Compact));
        const QString range = ranges.settingRangeRefusal(QByteArray(band.property), json);
        if (!range.isEmpty()) {
            return range;
        }
    }
    if (values.contains(QStringLiteral("FilterLow")) || values.contains(QStringLiteral("FilterHigh"))) {
        bool lowOk = false;
        bool highOk = false;
        const int low = text(QStringLiteral("FilterLow")).toInt(&lowOk);
        const int high = text(QStringLiteral("FilterHigh")).toInt(&highOk);
        // The words carry kImportFilterLowHzMin/Max and kImportFilterHighHzMin/Max.
        if (!lowOk || low < kImportFilterLowHzMin || low > kImportFilterLowHzMax) {
            return QStringLiteral("Choose a TX filter low cut from 0 to 5000 Hz.");
        }
        if (!highOk || high < kImportFilterHighHzMin || high > kImportFilterHighHzMax) {
            return QStringLiteral("Choose a TX filter high cut from 200 to 10000 Hz.");
        }
        if (low >= high) {
            return QStringLiteral("Choose a TX filter low cut below its high cut.");
        }
    }
    return {};
}

QHash<QString, QVariant> MicProfileManager::liveProfileValues(const TransmitModel* tx)
{
    return captureLiveValues(tx);
}

bool MicProfileManager::importProfile(const QString& rawName,
                                      const QHash<QString, QVariant>& values,
                                      TransmitModel* tx, QString* reason)
{
    const auto refuse = [reason](const QString& text) {
        if (reason) { *reason = text; }
        return false;
    };
    const QString name = normalizedProfileName(rawName);
    const QString nameRefusal = profileNameRefusal(name);
    if (!nameRefusal.isEmpty()) {
        return refuse(nameRefusal);
    }
    // This radio's wiring is not taken from a file.
    const QHash<QString, QVariant> portable = portableValues(values);
    const QStringList& known = liveKeyList();
    const bool anyKnown = std::any_of(portable.keyBegin(), portable.keyEnd(),
                                      [&known](const QString& key) { return known.contains(key); });
    if (!anyKnown) {
        return refuse(QStringLiteral("The transmit profile has no settings."));
    }
    const QString valueRefusal = importValuesRefusal(portable);
    if (!valueRefusal.isEmpty()) {
        return refuse(valueRefusal);
    }
    if (isStationMirror()) {
        // The Core checks again, keeps the keys it knows and answers
        // (stationRequestFinished); a request not sent is reported by the
        // requester.
        return m_stationRequester(StationRequest::Import, name, portable);
    }
    if (m_mac.isEmpty()) {
        return refuse(QStringLiteral("Connect a radio to import a transmit profile."));
    }

    QHash<QString, QVariant> merged = defaultProfileValues();
    if (tx != nullptr) {
        const QHash<QString, QVariant> live = captureLiveValues(tx);
        for (const QString& key : radioWiringKeys()) {
            merged.insert(key, live.value(key));
        }
        // A file from before PROC on/off was profile content leaves PROC as
        // it is (the file's own value, when it has one, replaces this below).
        merged.insert(QStringLiteral("CompanderOn"), live.value(QStringLiteral("CompanderOn")));
    }
    for (auto it = portable.constBegin(); it != portable.constEnd(); ++it) {
        if (known.contains(it.key())) {
            merged.insert(it.key(), it.value().toString());
        }
    }
    writeProfileKeys(name, merged);

    QStringList names = readManifest();
    if (!names.contains(name)) {
        names.append(name);
        writeManifest(names);
        emit profileListChanged();
    }
    if (!setActiveProfile(name, tx)) {
        return refuse(QStringLiteral("The transmit profile was stored but could not be selected."));
    }
    return true;
}

void MicProfileManager::removeProfileKeys(const QString& name)
{
    if (m_mac.isEmpty()) {
        return;
    }
    auto& s = AppSettings::instance();
    for (const QString& key : liveKeyList()) {
        s.remove(profileFieldKey(m_mac, name, key));
    }
}

bool MicProfileManager::saveProfile(const QString& rawName, const TransmitModel* tx)
{
    if (isStationMirror()) {
        // R-R3-49 (parity Task 3): the Core saves its own transmit settings
        // under this name (txProfile.save), with the same comma rule.
        // A name every profile list can show and every settings key can
        // hold (profileNameRefusal); the page says why before asking.
        return !rawName.isEmpty()
            && profileNameRefusal(normalizedProfileName(rawName)).isEmpty()
            && m_stationRequester(StationRequest::Save, rawName, {});
    }
    if (m_mac.isEmpty() || tx == nullptr) {
        return false;
    }

    // F.2 / Thetis precedent: setup.cs:9550-9552 [v2.10.3.13].
    // no more , in profile names, because it will make the tci tx profile messages look like they have multiple parts
    // existing ones will cause issues no doubt, but just not worth the effort to reparse the database
    QString name = rawName;
    name.replace(QLatin1Char(','), QLatin1Char('_'));

    if (name.isEmpty()) {
        return false;
    }
    // NereusSDR-original: no control characters and at most
    // kMaxProfileNameLength characters, as import takes.
    if (!profileNameRefusal(name).isEmpty()) {
        return false;
    }

    const QHash<QString, QVariant> values = captureLiveValues(tx);
    writeProfileKeys(name, values);

    QStringList names = readManifest();
    const bool wasInList = names.contains(name);
    if (!wasInList) {
        names.append(name);
        writeManifest(names);
        emit profileListChanged();
    }
    return true;
}

bool MicProfileManager::deleteProfile(const QString& name)
{
    if (isStationMirror()) {
        // R-R3-49 (parity Task 3): the last-profile rule answers here as it
        // does locally (the page shows its own words); the Core checks it
        // again. Otherwise the Core deletes it (txProfile.delete); a request
        // that is not sent has already said why.
        if (m_stationNames.size() <= 1) {
            return false;
        }
        m_stationRequester(StationRequest::Delete, name, {});
        return true;
    }
    if (m_mac.isEmpty()) {
        return false;
    }

    QStringList names = readManifest();

    // F.3 / Thetis precedent: setup.cs:9617-9624 [v2.10.3.13]
    //   if (comboTXProfileName.Items.Count == 1) { MessageBox.Show("It is not
    //   possible to delete the last remaining TX profile."); return; }
    if (names.size() <= 1) {
        qCWarning(lcDsp) << "It is not possible to delete the last remaining TX profile";
        return false;
    }

    if (!names.contains(name)) {
        return false;
    }

    removeProfileKeys(name);
    names.removeAll(name);
    writeManifest(names);

    // Active fallback.  If we just deleted the active profile, fall back to
    // the first remaining (sorted lexicographically — same surface the UI
    // sees via profileNames()).
    const QString currentActive = readActiveKey();
    if (currentActive == name) {
        QStringList sorted = names;
        std::sort(sorted.begin(), sorted.end());
        const QString fallback = sorted.first();
        writeActiveKey(fallback);
        emit activeProfileChanged(fallback);
    }

    emit profileListChanged();
    return true;
}

bool MicProfileManager::setActiveProfile(const QString& name, TransmitModel* tx)
{
    if (isStationMirror()) {
        // R-R3-49 (parity Task 3): the Core applies it (txProfile.select) and
        // reports its active profile back; nothing changes here until then.
        // Not sent, the combos go back to the Core's profile at once.
        if (name.isEmpty() || !m_stationRequester(StationRequest::Select, name, {})) {
            emit activeProfileChanged(m_stationActive);
            return false;
        }
        return true;
    }
    if (m_mac.isEmpty() || tx == nullptr) {
        return false;
    }

    const QStringList names = readManifest();
    if (!names.contains(name)) {
        return false;
    }

    const QHash<QString, QVariant> values = readProfileKeys(name);
    applyValuesToModel(values, tx);

    writeActiveKey(name);
    emit activeProfileChanged(name);
    // Freshly activated profile is by definition in sync with the stored state.
    emit profileModifiedChanged(false);
    return true;
}

bool MicProfileManager::saveActiveProfile(TransmitModel* tx)
{
    if (isStationMirror()) {
        return saveProfile(activeProfileName(), tx);
    }
    if (m_mac.isEmpty() || tx == nullptr) {
        return false;
    }
    const bool ok = saveProfile(activeProfileName(), tx);
    if (ok) {
        emit profileModifiedChanged(false);
    }
    return ok;
}

bool MicProfileManager::isActiveProfileModified(const TransmitModel* tx) const
{
    // A mirror holds no stored profile values to compare with.
    if (isStationMirror() || m_mac.isEmpty() || tx == nullptr) {
        return false;
    }
    const QString name = readActiveKey();
    if (name.isEmpty()) {
        // No active profile has been set yet — nothing to compare against.
        return false;
    }
    const QHash<QString, QVariant> stored = readProfileKeys(name);
    if (stored.isEmpty()) {
        // Profile key doesn't exist in AppSettings.
        return false;
    }

    // Plan 4 scope: compare FilterLow and FilterHigh only.
    // Plan 5 will expand this to all 93 profile fields.
    const int storedLow  = stored.value(QStringLiteral("FilterLow"),
                                         QStringLiteral("100")).toString().toInt();
    const int storedHigh = stored.value(QStringLiteral("FilterHigh"),
                                         QStringLiteral("2900")).toString().toInt();
    return (tx->filterLow() != storedLow || tx->filterHigh() != storedHigh);
}

// ---------------------------------------------------------------------------
// R-R3-49 (parity Task 3): a remote window's mirror of the Core's profiles.
// NereusSDR-original.
// ---------------------------------------------------------------------------

void MicProfileManager::setStationMirror(StationRequester requester)
{
    m_stationRequester = std::move(requester);
    m_mac.clear();
}

void MicProfileManager::applyStationProfiles(const QStringList& names)
{
    if (!isStationMirror() || names == m_stationNames) {
        return;
    }
    m_stationNames = names;
    emit profileListChanged();
}

void MicProfileManager::applyStationActiveProfile(const QString& name)
{
    if (!isStationMirror() || name == m_stationActive) {
        return;
    }
    m_stationActive = name;
    emit activeProfileChanged(name);
    emit profileModifiedChanged(false);
}

void MicProfileManager::reportStationRequestRefused()
{
    if (isStationMirror()) {
        emit activeProfileChanged(m_stationActive);
    }
}

void MicProfileManager::noteStationRequestSent(quint32 commandId)
{
    m_lastStationRequestId = commandId;
}

void MicProfileManager::claimStationRequest(quint32 commandId)
{
    m_claimedStationRequests.insert(commandId);
}

void MicProfileManager::releaseStationRequest(quint32 commandId)
{
    m_claimedStationRequests.remove(commandId);
}

void MicProfileManager::releaseAllStationRequests()
{
    m_claimedStationRequests.clear();
}

void MicProfileManager::reportStationRequestFinished(StationRequest request, quint32 commandId,
                                                     bool accepted, const QString& reason)
{
    // StationClient has read the claim for this answer.
    releaseStationRequest(commandId);
    if (isStationMirror()) {
        emit stationRequestFinished(request, commandId, accepted, reason);
    }
}

// ---------------------------------------------------------------------------
// Static helpers
// ---------------------------------------------------------------------------

QHash<QString, QVariant> MicProfileManager::defaultProfileValues()
{
    QHash<QString, QVariant> out;
    // Mic / VOX / MON (15)
    out.insert(QStringLiteral("MicGain"),              QStringLiteral("-6"));            // NereusSDR-original (plan §0 row 11)
    out.insert(QStringLiteral("Mic_Input_Boost"),      QStringLiteral("True"));          // console.cs:13237 [v2.10.3.13]
    out.insert(QStringLiteral("Mic_XLR"),              QStringLiteral("True"));          // console.cs:13249 [v2.10.3.13]
    out.insert(QStringLiteral("Line_Input_On"),        QStringLiteral("False"));         // console.cs:13213 [v2.10.3.13]
    out.insert(QStringLiteral("Line_Input_Level"),     QStringLiteral("0"));             // console.cs:13225 [v2.10.3.13]
    out.insert(QStringLiteral("Mic_TipRing"),          QStringLiteral("True"));          // setup.designer.cs:8683 [v2.10.3.13]
    out.insert(QStringLiteral("Mic_Bias"),             QStringLiteral("False"));         // setup.designer.cs:8779 [v2.10.3.13]
    out.insert(QStringLiteral("Mic_PTT_Disabled"),     QStringLiteral("False"));         // console.cs:19757 [v2.10.3.13]
    // line_in_gain + user_dig_out defaults (Task 2.4 of P1 full-parity epic).
    // Both default to 0 per Thetis ChannelMaster/networkproto1.c:600-601 [v2.10.3.13].
    out.insert(QStringLiteral("Mic_LineInGain"),       QStringLiteral("0"));
    out.insert(QStringLiteral("Mic_UserDigOut"),       QStringLiteral("0"));
    out.insert(QStringLiteral("Dexp_Threshold"),       QStringLiteral("-40"));           // NereusSDR-original (ptbVOX range -80..0)
    out.insert(QStringLiteral("VOX_GainScalar"),       QStringLiteral("1"));             // audio.cs:194 [v2.10.3.13]
    out.insert(QStringLiteral("VOX_HangTime"),         QStringLiteral("500"));           // setup.designer.cs:45020-45024 [v2.10.3.13]
    out.insert(QStringLiteral("AntiVox_Gain"),         QStringLiteral("0"));             // NereusSDR-original (Thetis udAntiVoxGain=1.0dB)
    // 3M-3a-iv post-bench refactor (Option A): AntiVox_Source_VAX default
    // seed dropped alongside the antiVoxSourceVax property.
    out.insert(QStringLiteral("MonitorVolume"),        QStringLiteral("0.5"));           // audio.cs:417 [v2.10.3.13]
    out.insert(QStringLiteral("Mic_Source"),           QStringLiteral("Pc"));            // NereusSDR-native (always-safe)

    // Two-tone is not profile content. Thetis TX profiles carry no
    // two-tone fields (database.cs:4299 AddTXProfileTable [v2.10.3.15]);
    // the level is a Setup value (setup.Designer.cs:62144-62173
    // [v2.10.3.15]). TransmitModel persists the live two-tone settings
    // under hardware/<mac>/tx/TwoTone*.

    // ── 3M-3a-i G — TX EQ + Leveler + ALC defaults (27 keys) ─────────────
    // From Thetis database.cs:4552-4594 [v2.10.3.13] (TXProfile schema).
    // EQ band/freq defaults from WDSP TXA.c:112-113 [v2.10.3.13]:
    //   default_F[1..10] = {32, 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000};
    //   default_G[1..10] = {-12, -12, -12, -1, +1, +4, +9, +12, -10, -10};
    //   //double default_G[11] =   {0.0,   0.0,   0.0,   0.0,   0.0,   0.0,    0.0,    0.0,    0.0,    0.0,     0.0};
    out.insert(QStringLiteral("TXEQEnabled"),    QStringLiteral("False"));   // database.cs:4553
    out.insert(QStringLiteral("TXEQPreamp"),     QStringLiteral("0"));       // database.cs:4554
    out.insert(QStringLiteral("TXEQ1"),          QStringLiteral("-12"));     // WDSP TXA.c:113 default_G[1]
    out.insert(QStringLiteral("TXEQ2"),          QStringLiteral("-12"));     // WDSP TXA.c:113 default_G[2]
    out.insert(QStringLiteral("TXEQ3"),          QStringLiteral("-12"));     // WDSP TXA.c:113 default_G[3]
    out.insert(QStringLiteral("TXEQ4"),          QStringLiteral("-1"));      // WDSP TXA.c:113 default_G[4]
    out.insert(QStringLiteral("TXEQ5"),          QStringLiteral("1"));       // WDSP TXA.c:113 default_G[5]
    out.insert(QStringLiteral("TXEQ6"),          QStringLiteral("4"));       // WDSP TXA.c:113 default_G[6]
    out.insert(QStringLiteral("TXEQ7"),          QStringLiteral("9"));       // WDSP TXA.c:113 default_G[7]
    out.insert(QStringLiteral("TXEQ8"),          QStringLiteral("12"));      // WDSP TXA.c:113 default_G[8]
    out.insert(QStringLiteral("TXEQ9"),          QStringLiteral("-10"));     // WDSP TXA.c:113 default_G[9]
    out.insert(QStringLiteral("TXEQ10"),         QStringLiteral("-10"));     // WDSP TXA.c:113 default_G[10]
    out.insert(QStringLiteral("TxEqFreq1"),      QStringLiteral("32"));      // WDSP TXA.c:112 default_F[1]
    out.insert(QStringLiteral("TxEqFreq2"),      QStringLiteral("63"));      // WDSP TXA.c:112 default_F[2]
    out.insert(QStringLiteral("TxEqFreq3"),      QStringLiteral("125"));     // WDSP TXA.c:112 default_F[3]
    out.insert(QStringLiteral("TxEqFreq4"),      QStringLiteral("250"));     // WDSP TXA.c:112 default_F[4]
    out.insert(QStringLiteral("TxEqFreq5"),      QStringLiteral("500"));     // WDSP TXA.c:112 default_F[5]
    out.insert(QStringLiteral("TxEqFreq6"),      QStringLiteral("1000"));    // WDSP TXA.c:112 default_F[6]
    out.insert(QStringLiteral("TxEqFreq7"),      QStringLiteral("2000"));    // WDSP TXA.c:112 default_F[7]
    out.insert(QStringLiteral("TxEqFreq8"),      QStringLiteral("4000"));    // WDSP TXA.c:112 default_F[8]
    out.insert(QStringLiteral("TxEqFreq9"),      QStringLiteral("8000"));    // WDSP TXA.c:112 default_F[9]
    out.insert(QStringLiteral("TxEqFreq10"),     QStringLiteral("16000"));   // WDSP TXA.c:112 default_F[10]
    // TX EQ blob (1) — opaque, forward-compat for imported Thetis profiles.
    // No Thetis database.cs row; column ships empty.  Phase 3M-3a-ii follow-up
    // Batch 6.
    out.insert(QStringLiteral("TXParaEQData"),   QString());
    // R-R3-49 (parity Task 4): From Thetis database.cs:4552 [v2.10.3.15]:
    //   dr["EQUseLegacy"] = true;
    // Every factory profile in database.cs sets it true too (4787 through
    // 9199), so no factory profile overrides it.
    out.insert(QStringLiteral("EQUseLegacy"),    QStringLiteral("True"));
    out.insert(QStringLiteral("Lev_On"),         QStringLiteral("True"));    // database.cs:4584
    out.insert(QStringLiteral("Lev_MaxGain"),    QStringLiteral("15"));      // database.cs:4586
    out.insert(QStringLiteral("Lev_Decay"),      QStringLiteral("100"));     // database.cs:4588
    out.insert(QStringLiteral("ALC_MaximumGain"), QStringLiteral("3"));      // database.cs:4592
    out.insert(QStringLiteral("ALC_Decay"),      QStringLiteral("10"));      // database.cs:4594

    // ── 3M-3a-ii G — CFC + CPDR + CESSB + PhRot defaults (42 keys) ───────
    // From Thetis database.cs:4724-4768 [v2.10.3.13] (the "Default" factory
    // profile row, which is also the bundle-default baseline) +
    // database.cs:4580 (CompanderLevel) + database.cs:4689 (CESSB_On).
    // Phase Rotator (4)
    out.insert(QStringLiteral("CFCPhaseRotatorEnabled"), QStringLiteral("False"));   // database.cs:4726
    out.insert(QStringLiteral("CFCPhaseReverseEnabled"), QStringLiteral("False"));   // database.cs:4727
    out.insert(QStringLiteral("CFCPhaseRotatorFreq"),    QStringLiteral("338"));     // database.cs:4729
    out.insert(QStringLiteral("CFCPhaseRotatorStages"),  QStringLiteral("8"));       // database.cs:4730
    // CFC scalars (4)
    out.insert(QStringLiteral("CFCEnabled"),         QStringLiteral("False"));       // database.cs:4724
    out.insert(QStringLiteral("CFCPostEqEnabled"),   QStringLiteral("False"));       // database.cs:4725
    out.insert(QStringLiteral("CFCPreComp"),         QStringLiteral("0"));           // database.cs:4732
    out.insert(QStringLiteral("CFCPostEqGain"),      QStringLiteral("0"));           // database.cs:4733
    // CFC profile arrays (30) — CFCPreComp0..9 = 5 × 10 (database.cs:4735-4744),
    // CFCPostEqGain0..9 = 0 × 10 (database.cs:4746-4755), CFCEqFreq grid
    // 0/125/250/500/1000/2000/3000/4000/5000/10000 (database.cs:4757-4766).
    for (int i = 0; i < 10; ++i) {
        out.insert(QStringLiteral("CFCPreComp%1").arg(i),    QStringLiteral("5"));   // database.cs:4735-4744
        out.insert(QStringLiteral("CFCPostEqGain%1").arg(i), QStringLiteral("0"));   // database.cs:4746-4755
    }
    out.insert(QStringLiteral("CFCEqFreq0"), QStringLiteral("0"));      // database.cs:4757
    out.insert(QStringLiteral("CFCEqFreq1"), QStringLiteral("125"));    // database.cs:4758
    out.insert(QStringLiteral("CFCEqFreq2"), QStringLiteral("250"));    // database.cs:4759
    out.insert(QStringLiteral("CFCEqFreq3"), QStringLiteral("500"));    // database.cs:4760
    out.insert(QStringLiteral("CFCEqFreq4"), QStringLiteral("1000"));   // database.cs:4761
    out.insert(QStringLiteral("CFCEqFreq5"), QStringLiteral("2000"));   // database.cs:4762
    out.insert(QStringLiteral("CFCEqFreq6"), QStringLiteral("3000"));   // database.cs:4763
    out.insert(QStringLiteral("CFCEqFreq7"), QStringLiteral("4000"));   // database.cs:4764
    out.insert(QStringLiteral("CFCEqFreq8"), QStringLiteral("5000"));   // database.cs:4765
    out.insert(QStringLiteral("CFCEqFreq9"), QStringLiteral("10000"));  // database.cs:4766
    // CFC blob (1) — opaque, forward-compat for imported Thetis profiles.
    out.insert(QStringLiteral("CFCParaEQData"), QString());                          // database.cs:4768
    // CPDR (2). Thetis ships its own "Default" with the compressor on
    // (database.cs:4583 [v2.10.3.15]: dr["CompanderOn"] = true;). Ours stays
    // off, as TransmitModel starts, so choosing Default does not begin to
    // compress a voice that NereusSDR has always sent uncompressed.
    out.insert(QStringLiteral("CompanderOn"),    QStringLiteral("False"));           // NereusSDR-original
    out.insert(QStringLiteral("CompanderLevel"), QStringLiteral("2"));               // database.cs:4580
    out.insert(QStringLiteral("AM_Carrier_Level"), QStringLiteral("100"));           // database.cs AddTXProfileTable AM_Carrier_Level
    // CESSB (1)
    out.insert(QStringLiteral("CESSB_On"), QStringLiteral("False"));                 // database.cs:4689

    // ── Plan 4 D1 — TX filter bandwidth (2 keys) ─────────────────────────
    // NereusSDR-original defaults: 100/2900 Hz (USB voice typical SSB).
    // Per Plan 4 spec §Task 2 (docs/superpowers/plans/2026-05-01-tx-bandwidth.md).
    out.insert(QStringLiteral("FilterLow"),  QStringLiteral("100"));   // Plan 4 D1 — USB voice SSB default
    out.insert(QStringLiteral("FilterHigh"), QStringLiteral("2900"));  // Plan 4 D1 — USB voice SSB default

    // ── 3M-3a-iii Tasks 7-10 — DEXP defaults (11 keys) ────────────────────
    // From Thetis setup.Designer.cs:44755-45250 [v2.10.3.13] (grpDEXPVOX +
    // grpDEXPLookAhead + grpSCF on tpDSPVOXDE).  Defaults match TransmitModel
    // m_dexp* member initializers (see TransmitModel.h:642-808).
    out.insert(QStringLiteral("DEXP_Enabled"),                  QStringLiteral("False"));   // setup.Designer.cs:45140 (chkDEXPEnable)
    out.insert(QStringLiteral("DEXP_DetectorTauMs"),            QStringLiteral("20"));      // setup.Designer.cs:45093 (udDEXPDetTau.Value)
    out.insert(QStringLiteral("DEXP_AttackTimeMs"),             QStringLiteral("2"));       // setup.Designer.cs:45050 (udDEXPAttack.Value)
    out.insert(QStringLiteral("DEXP_ReleaseTimeMs"),            QStringLiteral("100"));     // setup.Designer.cs:44990 (udDEXPRelease.Value)
    out.insert(QStringLiteral("DEXP_ExpansionRatioDb"),         QStringLiteral("10"));      // setup.Designer.cs:44900 (udDEXPExpansionRatio.Value)
    out.insert(QStringLiteral("DEXP_HysteresisRatioDb"),        QStringLiteral("2"));       // setup.Designer.cs:44869 (udDEXPHysteresisRatio.Value, scaled)
    out.insert(QStringLiteral("DEXP_LookAheadEnabled"),         QStringLiteral("True"));    // setup.Designer.cs:44808 (chkDEXPLookAheadEnable.Checked)
    out.insert(QStringLiteral("DEXP_LookAheadMs"),              QStringLiteral("60"));      // setup.Designer.cs:44788 (udDEXPLookAhead.Value)
    out.insert(QStringLiteral("DEXP_LowCutHz"),                 QStringLiteral("500"));     // setup.Designer.cs:45240 (udSCFLowCut.Value)
    out.insert(QStringLiteral("DEXP_HighCutHz"),                QStringLiteral("1500"));    // setup.Designer.cs:45210 (udSCFHighCut.Value)
    out.insert(QStringLiteral("DEXP_SideChannelFilterEnabled"), QStringLiteral("True"));    // setup.Designer.cs:45250 (chkSCFEnable.Checked)
    return out;
}

QHash<QString, QVariant> MicProfileManager::captureLiveValues(const TransmitModel* tx)
{
    QHash<QString, QVariant> out;
    if (tx == nullptr) {
        return out;
    }

    // Mic / VOX / MON (15)
    out.insert(QStringLiteral("MicGain"),              QString::number(tx->micGainDb()));
    out.insert(QStringLiteral("Mic_Input_Boost"),      tx->micBoost()      ? QStringLiteral("True") : QStringLiteral("False"));
    out.insert(QStringLiteral("Mic_XLR"),              tx->micXlr()        ? QStringLiteral("True") : QStringLiteral("False"));
    out.insert(QStringLiteral("Line_Input_On"),        tx->lineIn()        ? QStringLiteral("True") : QStringLiteral("False"));
    out.insert(QStringLiteral("Line_Input_Level"),     QString::number(tx->lineInBoost()));
    out.insert(QStringLiteral("Mic_TipRing"),          tx->micTipRing()    ? QStringLiteral("True") : QStringLiteral("False"));
    out.insert(QStringLiteral("Mic_Bias"),             tx->micBias()       ? QStringLiteral("True") : QStringLiteral("False"));
    out.insert(QStringLiteral("Mic_PTT_Disabled"),     tx->micPttDisabled() ? QStringLiteral("True") : QStringLiteral("False"));
    // line_in_gain + user_dig_out (Task 2.4 of P1 full-parity epic)
    out.insert(QStringLiteral("Mic_LineInGain"),       QString::number(tx->lineInGain()));
    out.insert(QStringLiteral("Mic_UserDigOut"),       QString::number(tx->userDigOut()));
    out.insert(QStringLiteral("Dexp_Threshold"),       QString::number(tx->voxThresholdDb()));
    out.insert(QStringLiteral("VOX_GainScalar"),       QString::number(static_cast<double>(tx->voxGainScalar())));
    out.insert(QStringLiteral("VOX_HangTime"),         QString::number(tx->voxHangTimeMs()));
    out.insert(QStringLiteral("AntiVox_Gain"),         QString::number(tx->antiVoxGainDb()));
    // 3M-3a-iv post-bench refactor (Option A): AntiVox_Source_VAX bundle
    // write dropped alongside the antiVoxSourceVax property.
    out.insert(QStringLiteral("MonitorVolume"),        QString::number(static_cast<double>(tx->monitorVolume())));
    out.insert(QStringLiteral("Mic_Source"),
               tx->micSource() == MicSource::Radio ? QStringLiteral("Radio") : QStringLiteral("Pc"));

    // Two-tone is not profile content. Thetis TX profiles carry no
    // two-tone fields (database.cs:4299 AddTXProfileTable [v2.10.3.15]);
    // the level is a Setup value (setup.Designer.cs:62144-62173
    // [v2.10.3.15]). TransmitModel persists the live two-tone settings
    // under hardware/<mac>/tx/TwoTone*.

    // ── 3M-3a-i G — TX EQ + Leveler + ALC live capture (27 keys) ─────────
    out.insert(QStringLiteral("TXEQEnabled"),
               tx->txEqEnabled() ? QStringLiteral("True") : QStringLiteral("False"));
    out.insert(QStringLiteral("TXEQPreamp"), QString::number(tx->txEqPreamp()));
    for (int i = 0; i < 10; ++i) {
        out.insert(QStringLiteral("TXEQ%1").arg(i + 1),
                   QString::number(tx->txEqBand(i)));
        out.insert(QStringLiteral("TxEqFreq%1").arg(i + 1),
                   QString::number(tx->txEqFreq(i)));
    }
    // TX EQ blob (1) — opaque QString fits QVariant directly.  Phase 3M-3a-ii
    // follow-up Batch 6.
    out.insert(QStringLiteral("TXParaEQData"), tx->txEqParaEqData());
    out.insert(QStringLiteral("EQUseLegacy"),
               tx->txEqUseLegacy() ? QStringLiteral("True") : QStringLiteral("False"));
    out.insert(QStringLiteral("Lev_On"),
               tx->txLevelerOn() ? QStringLiteral("True") : QStringLiteral("False"));
    out.insert(QStringLiteral("Lev_MaxGain"), QString::number(tx->txLevelerMaxGain()));
    out.insert(QStringLiteral("Lev_Decay"),   QString::number(tx->txLevelerDecay()));
    out.insert(QStringLiteral("ALC_MaximumGain"), QString::number(tx->txAlcMaxGain()));
    out.insert(QStringLiteral("ALC_Decay"),       QString::number(tx->txAlcDecay()));

    // ── 3M-3a-ii G — CFC + CPDR + CESSB + PhRot live capture (42 keys) ─────────
    // Bundle keys + defaults match Batch 4 (commit 2b3219e); see
    // src/core/MicProfileManager.cpp:135-188 for the kKeys list and
    // defaultProfileValues() for baseline values.  TM getter/setter names
    // from Batch 2 (commit 12c1b01); see src/models/TransmitModel.h.
    // Phase Rotator (4)
    out.insert(QStringLiteral("CFCPhaseRotatorEnabled"),
               tx->phaseRotatorEnabled() ? QStringLiteral("True") : QStringLiteral("False"));
    out.insert(QStringLiteral("CFCPhaseReverseEnabled"),
               tx->phaseReverseEnabled() ? QStringLiteral("True") : QStringLiteral("False"));
    out.insert(QStringLiteral("CFCPhaseRotatorFreq"),
               QString::number(tx->phaseRotatorFreqHz()));
    out.insert(QStringLiteral("CFCPhaseRotatorStages"),
               QString::number(tx->phaseRotatorStages()));
    // CFC scalars (4)
    out.insert(QStringLiteral("CFCEnabled"),
               tx->cfcEnabled() ? QStringLiteral("True") : QStringLiteral("False"));
    out.insert(QStringLiteral("CFCPostEqEnabled"),
               tx->cfcPostEqEnabled() ? QStringLiteral("True") : QStringLiteral("False"));
    out.insert(QStringLiteral("CFCPreComp"),    QString::number(tx->cfcPrecompDb()));
    out.insert(QStringLiteral("CFCPostEqGain"), QString::number(tx->cfcPostEqGainDb()));
    // CFC profile arrays (30) — bundle keys are 0-indexed (CFC*0..9) per
    // Thetis column naming; see brief table.
    for (int i = 0; i < 10; ++i) {
        out.insert(QStringLiteral("CFCEqFreq%1").arg(i),
                   QString::number(tx->cfcEqFreq(i)));
        out.insert(QStringLiteral("CFCPreComp%1").arg(i),
                   QString::number(tx->cfcCompression(i)));
        out.insert(QStringLiteral("CFCPostEqGain%1").arg(i),
                   QString::number(tx->cfcPostEqBandGain(i)));
    }
    // CFC blob (1) — opaque QString fits QVariant directly.
    out.insert(QStringLiteral("CFCParaEQData"), tx->cfcParaEqData());
    // CPDR (2). From Thetis setup.cs:3629 [v2.10.3.15]:
    //   dr["CompanderOn"] = console.CPDR;
    out.insert(QStringLiteral("CompanderOn"),
               tx->cpdrOn() ? QStringLiteral("True") : QStringLiteral("False"));
    out.insert(QStringLiteral("CompanderLevel"), QString::number(tx->cpdrLevelDb()));
    out.insert(QStringLiteral("AM_Carrier_Level"), QString::number(tx->amCarrierLevel()));
    // CESSB (1)
    out.insert(QStringLiteral("CESSB_On"),
               tx->cessbOn() ? QStringLiteral("True") : QStringLiteral("False"));

    // ── Plan 4 D1 — TX filter bandwidth (2 keys) ─────────────────────────
    out.insert(QStringLiteral("FilterLow"),  QString::number(tx->filterLow()));
    out.insert(QStringLiteral("FilterHigh"), QString::number(tx->filterHigh()));

    // ── 3M-3a-iii Tasks 7-10 — DEXP live capture (11 keys) ───────────────
    // Bundle keys + defaults match the kKeys list (liveKeyList()) and
    // defaultProfileValues() above.  TM getter names from TransmitModel.h
    // [v2.10.3.13]:642-808 (Tasks 7-10 envelope/ratios/look-ahead/SCF).
    out.insert(QStringLiteral("DEXP_Enabled"),
               tx->dexpEnabled() ? QStringLiteral("True") : QStringLiteral("False"));
    out.insert(QStringLiteral("DEXP_DetectorTauMs"),
               QString::number(tx->dexpDetectorTauMs()));
    out.insert(QStringLiteral("DEXP_AttackTimeMs"),
               QString::number(tx->dexpAttackTimeMs()));
    out.insert(QStringLiteral("DEXP_ReleaseTimeMs"),
               QString::number(tx->dexpReleaseTimeMs()));
    out.insert(QStringLiteral("DEXP_ExpansionRatioDb"),
               QString::number(tx->dexpExpansionRatioDb()));
    out.insert(QStringLiteral("DEXP_HysteresisRatioDb"),
               QString::number(tx->dexpHysteresisRatioDb()));
    out.insert(QStringLiteral("DEXP_LookAheadEnabled"),
               tx->dexpLookAheadEnabled() ? QStringLiteral("True") : QStringLiteral("False"));
    out.insert(QStringLiteral("DEXP_LookAheadMs"),
               QString::number(tx->dexpLookAheadMs()));
    out.insert(QStringLiteral("DEXP_LowCutHz"),
               QString::number(tx->dexpLowCutHz()));
    out.insert(QStringLiteral("DEXP_HighCutHz"),
               QString::number(tx->dexpHighCutHz()));
    out.insert(QStringLiteral("DEXP_SideChannelFilterEnabled"),
               tx->dexpSideChannelFilterEnabled() ? QStringLiteral("True") : QStringLiteral("False"));
    return out;
}

void MicProfileManager::applyValuesToModel(const QHash<QString, QVariant>& values,
                                           TransmitModel* tx)
{
    if (tx == nullptr) {
        return;
    }

    auto take = [&](const QString& key, const QString& def) -> QString {
        const auto it = values.constFind(key);
        if (it == values.constEnd()) {
            return def;
        }
        return it.value().toString();
    };

    // Mic / VOX / MON
    tx->setMicGainDb(take(QStringLiteral("MicGain"), QStringLiteral("-6")).toInt());
    tx->setMicBoost(take(QStringLiteral("Mic_Input_Boost"), QStringLiteral("True")) == QLatin1String("True"));
    tx->setMicXlr(take(QStringLiteral("Mic_XLR"), QStringLiteral("True")) == QLatin1String("True"));
    tx->setLineIn(take(QStringLiteral("Line_Input_On"), QStringLiteral("False")) == QLatin1String("True"));
    tx->setLineInBoost(take(QStringLiteral("Line_Input_Level"), QStringLiteral("0")).toDouble());
    tx->setMicTipRing(take(QStringLiteral("Mic_TipRing"), QStringLiteral("True")) == QLatin1String("True"));
    tx->setMicBias(take(QStringLiteral("Mic_Bias"), QStringLiteral("False")) == QLatin1String("True"));
    tx->setMicPttDisabled(take(QStringLiteral("Mic_PTT_Disabled"), QStringLiteral("False")) == QLatin1String("True"));
    // line_in_gain + user_dig_out (Task 2.4)
    // Radio codec lane (2026-09-30): Mic_LineInGain is not applied. The
    // index follows Line_Input_Level (setLineInBoost above), as Thetis
    // SetMicGain derives it from line_in_boost (console.cs:40928-40932
    // [v2.10.3.15]); the key is still written, and ignored here.
    tx->setUserDigOut(take(QStringLiteral("Mic_UserDigOut"), QStringLiteral("0")).toInt());
    tx->setVoxThresholdDb(take(QStringLiteral("Dexp_Threshold"), QStringLiteral("-40")).toInt());
    tx->setVoxGainScalar(take(QStringLiteral("VOX_GainScalar"), QStringLiteral("1")).toFloat());
    tx->setVoxHangTimeMs(take(QStringLiteral("VOX_HangTime"), QStringLiteral("500")).toInt());
    tx->setAntiVoxGainDb(take(QStringLiteral("AntiVox_Gain"), QStringLiteral("0")).toInt());
    // 3M-3a-iv post-bench refactor (Option A): AntiVox_Source_VAX bundle
    // load dropped alongside the antiVoxSourceVax property.
    tx->setMonitorVolume(take(QStringLiteral("MonitorVolume"), QStringLiteral("0.5")).toFloat());

    const QString micSrc = take(QStringLiteral("Mic_Source"), QStringLiteral("Pc"));
    tx->setMicSource(micSrc == QLatin1String("Radio") ? MicSource::Radio : MicSource::Pc);

    // Two-tone is not profile content. Thetis TX profiles carry no
    // two-tone fields (database.cs:4299 AddTXProfileTable [v2.10.3.15]);
    // the level is a Setup value (setup.Designer.cs:62144-62173
    // [v2.10.3.15]). TransmitModel persists the live two-tone settings
    // under hardware/<mac>/tx/TwoTone*.

    // ── 3M-3a-i G — TX EQ + Leveler + ALC apply-to-model (27 keys) ───────
    // Defaults match the EQ/Lev/ALC defaults in defaultProfileValues() above.
    tx->setTxEqEnabled(take(QStringLiteral("TXEQEnabled"), QStringLiteral("False"))
                            == QLatin1String("True"));
    tx->setTxEqPreamp(take(QStringLiteral("TXEQPreamp"), QStringLiteral("0")).toInt());
    static constexpr int kDefaultG[10] = {-12, -12, -12, -1, 1, 4, 9, 12, -10, -10};
    static constexpr int kDefaultF[10] = {32, 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000};
    for (int i = 0; i < 10; ++i) {
        tx->setTxEqBand(i, take(QStringLiteral("TXEQ%1").arg(i + 1),
                                 QString::number(kDefaultG[i])).toInt());
        tx->setTxEqFreq(i, take(QStringLiteral("TxEqFreq%1").arg(i + 1),
                                 QString::number(kDefaultF[i])).toInt());
    }
    // TX EQ blob (1) — opaque QString; empty default (no Thetis row).  Phase
    // 3M-3a-ii follow-up Batch 6.
    tx->setTxEqParaEqData(take(QStringLiteral("TXParaEQData"), QString()));
    // R-R3-49 (parity Task 4): From Thetis setup.cs:9318 [v2.10.3.15]:
    //   console.EQForm.UsingLegacyEQ = (bool)dr["EQUseLegacy"];
    // (the restore above it: // diable the vacs, so we can make changes without them trying to re-init etc MW0LGE_21dk5
    //  [original inline comment from setup.cs:9313])
    tx->setTxEqUseLegacy(take(QStringLiteral("EQUseLegacy"), QStringLiteral("True"))
                             != QLatin1String("False"));
    tx->setTxLevelerOn(take(QStringLiteral("Lev_On"), QStringLiteral("True"))
                            == QLatin1String("True"));
    tx->setTxLevelerMaxGain(take(QStringLiteral("Lev_MaxGain"), QStringLiteral("15")).toInt());
    tx->setTxLevelerDecay(take(QStringLiteral("Lev_Decay"), QStringLiteral("100")).toInt());
    tx->setTxAlcMaxGain(take(QStringLiteral("ALC_MaximumGain"), QStringLiteral("3")).toInt());
    tx->setTxAlcDecay(take(QStringLiteral("ALC_Decay"), QStringLiteral("10")).toInt());

    // ── 3M-3a-ii G — CFC + CPDR + CESSB + PhRot apply-to-model (42 keys) ─────
    // Bundle keys + defaults match Batch 4 (commit 2b3219e); see
    // src/core/MicProfileManager.cpp:135-188 for the kKeys list and
    // defaultProfileValues() for baseline values.  TM getter/setter names
    // from Batch 2 (commit 12c1b01); see src/models/TransmitModel.h.
    // Phase Rotator (4) — defaults from database.cs:4726-4730 [v2.10.3.13].
    tx->setPhaseRotatorEnabled(take(QStringLiteral("CFCPhaseRotatorEnabled"),
                                     QStringLiteral("False")) == QLatin1String("True"));
    tx->setPhaseReverseEnabled(take(QStringLiteral("CFCPhaseReverseEnabled"),
                                     QStringLiteral("False")) == QLatin1String("True"));
    tx->setPhaseRotatorFreqHz(take(QStringLiteral("CFCPhaseRotatorFreq"),
                                    QStringLiteral("338")).toInt());
    tx->setPhaseRotatorStages(take(QStringLiteral("CFCPhaseRotatorStages"),
                                    QStringLiteral("8")).toInt());
    // CFC scalars (4) — defaults from database.cs:4724-4733 [v2.10.3.13].
    tx->beginCfcProfileRestore();
    tx->setCfcEnabled(take(QStringLiteral("CFCEnabled"),
                            QStringLiteral("False")) == QLatin1String("True"));
    tx->setCfcPostEqEnabled(take(QStringLiteral("CFCPostEqEnabled"),
                                  QStringLiteral("False")) == QLatin1String("True"));
    // The incoming profile's legacy fields precede its paired curve.
    // Keep those setters from patching the previously active paired curve
    // or reaching WDSP before the final CFCParaEQData field is installed.
    tx->setCfcPrecompDb(take(QStringLiteral("CFCPreComp"),    QStringLiteral("0")).toInt());
    tx->setCfcPostEqGainDb(take(QStringLiteral("CFCPostEqGain"), QStringLiteral("0")).toInt());
    // CFC profile arrays (30) — defaults from database.cs:4735-4766 [v2.10.3.13].
    //   CFCEqFreq{0..9}    = {0, 125, 250, 500, 1000, 2000, 3000, 4000, 5000, 10000}
    //   CFCPreComp{0..9}   = 5 (per-band G[])
    //   CFCPostEqGain{0..9} = 0 (per-band E[])
    static constexpr int kDefaultCfcFreq[10] = {0, 125, 250, 500, 1000, 2000, 3000, 4000, 5000, 10000};
    static constexpr int kDefaultCfcComp[10] = {5, 5, 5, 5, 5, 5, 5, 5, 5, 5};
    static constexpr int kDefaultCfcPostEq[10] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    for (int i = 0; i < 10; ++i) {
        tx->setCfcEqFreq(i, take(QStringLiteral("CFCEqFreq%1").arg(i),
                                  QString::number(kDefaultCfcFreq[i])).toInt());
        tx->setCfcCompression(i, take(QStringLiteral("CFCPreComp%1").arg(i),
                                       QString::number(kDefaultCfcComp[i])).toInt());
        tx->setCfcPostEqBandGain(i, take(QStringLiteral("CFCPostEqGain%1").arg(i),
                                          QString::number(kDefaultCfcPostEq[i])).toInt());
    }
    // CFC blob (1) — opaque QString; empty default per database.cs:4768.
    tx->setCfcParaEqData(take(QStringLiteral("CFCParaEQData"), QString()));
    tx->endCfcProfileRestore();
    // CPDR (2). From Thetis setup.cs:9341-9342 [v2.10.3.15]:
    //   console.CPDR = (bool)dr["CompanderOn"];
    //   console.CPDRLevel = (int)dr["CompanderLevel"];
    // NereusSDR-original: profiles saved before 2026-12-29 have no
    // CompanderOn. They leave PROC as it is until they are saved again.
    const auto companderOn = values.constFind(QStringLiteral("CompanderOn"));
    if (companderOn != values.constEnd()) {
        tx->setCpdrOn(companderOn->toString() == QLatin1String("True"));
    }
    tx->setCpdrLevelDb(take(QStringLiteral("CompanderLevel"), QStringLiteral("2")).toInt());
    tx->setAmCarrierLevel(take(QStringLiteral("AM_Carrier_Level"), QStringLiteral("100")).toInt());
    // CESSB (1)
    tx->setCessbOn(take(QStringLiteral("CESSB_On"), QStringLiteral("False"))
                        == QLatin1String("True"));

    // ── Plan 4 D1 — TX filter bandwidth (2 keys) ─────────────────────────
    // Defaults 100/2900 (USB voice typical SSB) per Plan 4 spec §Task 2.
    tx->setFilterLow( take(QStringLiteral("FilterLow"),  QStringLiteral("100")).toInt());
    tx->setFilterHigh(take(QStringLiteral("FilterHigh"), QStringLiteral("2900")).toInt());

    // ── 3M-3a-iii Tasks 7-10 — DEXP apply-to-model (11 keys) ─────────────
    // Defaults match defaultProfileValues() above and the TransmitModel
    // m_dexp* member initializers.  TM setter names from TransmitModel.h
    // [v2.10.3.13]:1372-1388.  Setters internally clamp to the range
    // constants documented on each getter.
    tx->setDexpEnabled(take(QStringLiteral("DEXP_Enabled"),
                             QStringLiteral("False")) == QLatin1String("True"));
    tx->setDexpDetectorTauMs(take(QStringLiteral("DEXP_DetectorTauMs"),
                                   QStringLiteral("20")).toDouble());
    tx->setDexpAttackTimeMs(take(QStringLiteral("DEXP_AttackTimeMs"),
                                  QStringLiteral("2")).toDouble());
    tx->setDexpReleaseTimeMs(take(QStringLiteral("DEXP_ReleaseTimeMs"),
                                   QStringLiteral("100")).toDouble());
    tx->setDexpExpansionRatioDb(take(QStringLiteral("DEXP_ExpansionRatioDb"),
                                      QStringLiteral("10")).toDouble());
    tx->setDexpHysteresisRatioDb(take(QStringLiteral("DEXP_HysteresisRatioDb"),
                                       QStringLiteral("2")).toDouble());
    tx->setDexpLookAheadEnabled(take(QStringLiteral("DEXP_LookAheadEnabled"),
                                      QStringLiteral("True")) == QLatin1String("True"));
    tx->setDexpLookAheadMs(take(QStringLiteral("DEXP_LookAheadMs"),
                                 QStringLiteral("60")).toDouble());
    tx->setDexpLowCutHz(take(QStringLiteral("DEXP_LowCutHz"),
                              QStringLiteral("500")).toDouble());
    tx->setDexpHighCutHz(take(QStringLiteral("DEXP_HighCutHz"),
                               QStringLiteral("1500")).toDouble());
    tx->setDexpSideChannelFilterEnabled(take(QStringLiteral("DEXP_SideChannelFilterEnabled"),
                                              QStringLiteral("True")) == QLatin1String("True"));
}

} // namespace NereusSDR
