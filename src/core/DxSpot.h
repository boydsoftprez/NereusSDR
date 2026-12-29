// SPDX-License-Identifier: GPL-3.0-or-later
//
// NereusSDR - DX spot value type
//
// Ported from AetherSDR src/core/DxClusterClient.h:13-23 [@0cd4559].
// AetherSDR is (C) its contributors and is licensed GPL-3.0-or-later
// (see https://github.com/ten9876/AetherSDR/blob/main/LICENSE).
//
// Modification history (NereusSDR):
//   2026-12-17 - Carry each station's reported sideband with its dial.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-05-10  J.J. Boyd / KG4VCF  Phase 3J-2 Task B1. Extracted DxSpot
//                                    from AetherSDR's DxClusterClient.h
//                                    so that multiple spot-ingest clients
//                                    (SpotCollector, RBN, WSJT-X, POTA,
//                                    FreeDV, PSK) can share the type
//                                    without pulling in DX-cluster code.
//                                    Added "source" comment to list the
//                                    full set of expected source labels.
//                                    AI tooling: Anthropic Claude Code.
//   2026-05-10  J.J. Boyd / KG4VCF  Phase 3J-2 Task B4. Added
//                                    Q_DECLARE_METATYPE so DxSpot can flow
//                                    through QSignalSpy in the
//                                    tst_wsjtx_decoder test (the WSJT-X
//                                    parser tests are the first ones that
//                                    spy on `spotReceived(DxSpot)` rather
//                                    than calling a parser seam
//                                    synchronously).
//   2026-10-08  J.J. Boyd / KG4VCF  Rotor control plan Task 8: bearingDeg,
//                                    the Core's short-path bearing to a
//                                    spot it serves (-1 for any other),
//                                    for the Spot Hub's Bearing column.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-12-28  J.J. Boyd / KG4VCF  mode, for a WSJT-X decode, whose text
//                                    does not name it. AI-assisted via
//                                    Anthropic Claude Code.

#pragma once

#include <QMetaType>
#include <QString>
#include <QTime>

namespace NereusSDR {

// From AetherSDR src/core/DxClusterClient.h:13-23 [@0cd4559]
struct DxSpot {
    QString spotterCall;     // W3LPL
    double  freqMhz{0.0};    // 14.025 (converted from kHz)
    QString dxCall;          // JA1ABC
    QString comment;         // "CW big signal"
    QTime   utcTime;         // 18:24 UTC
    QString source;          // "Cluster", "RBN", "WSJT-X", "SpotCollector", "POTA", "FreeDV", "PSK"
    QString color;           // #AARRGGBB for radio spot color (optional)
    int     snr{0};          // signal-to-noise ratio (dB)
    int     lifetimeSec{0};  // 0 = use source default from AppSettings
    // NereusSDR addition (rotor control plan Task 8): the Core's short-path
    // bearing to the spot (a spot record's bearingDeg), 0 to under 360; -1
    // when the Core served none or the spot is from this computer's own
    // sources. Never 0 for "not known".
    double  bearingDeg{-1.0};
    QString reportedSideband; // FreeDV self-report, empty when unknown
    QString mode;            // NereusSDR addition: what the source itself says, "FT8"; empty when it does not
};

}  // namespace NereusSDR

Q_DECLARE_METATYPE(NereusSDR::DxSpot)
