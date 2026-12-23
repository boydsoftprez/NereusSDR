#pragma once

// =================================================================
// src/core/RxJack.h  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. A receive input named by the jack it
// is on, and the one table that says how each jack is reached: which ADC
// hears it, and which antenna relay settings connect it. Thetis ties the
// receive antenna to the band and has no per-slice jack.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-22: Transverters (VHF0-VHF13): the typed receive jack and the
//               jack table. J.J. Boyd (KG4VCF), AI-assisted via Claude
//               Code.
//   2026-12-22: The Hermes Lite 2 I/O board's Alt RX input. J.J. Boyd
//               (KG4VCF), AI-assisted via Claude Code.
// =================================================================

#include <QList>
#include <QString>

#include <optional>

namespace NereusSDR {

struct BoardCapabilities;
struct SkuUiProfile;

/// A receive input on the back of the radio.
enum class RxJack {
    SameAsIfBand,  ///< A transverter's input only: the IF band's own antenna.
    Ant1,
    Ant2,
    Ant3,
    RxOnly1,       ///< First receive-only input (BYPS, EXT2 or RX1 by model).
    RxOnly2,       ///< Second receive-only input (EXT1 or RX2 by model).
    XvtrIn,        ///< The transverter receive input.
    Rx2,           ///< The jack that feeds the second ADC's own filters.
    Hl2AltRx       ///< The Hermes Lite 2 I/O board's receive input.
};

/// How a jack is reached. When `offered` is false the radio does not have
/// the jack and the other fields are all zero.
struct JackRoute {
    int  adc{0};        ///< ADC that hears the jack.
    int  trxAnt{0};     ///< ANT relay, 1 to 3; 0 = the jack does not use it.
    int  rxOnlyAnt{0};  ///< Receive-only input, 1 to 3; 0 = none.
    bool offered{false};
};

/// The jack table. `bandTrxAnt` is the band's own ANT (1 to 3), which the
/// receive-only and XVTR IN jacks keep. `ioBoardFound` is whether a Hermes
/// Lite 2 reported its I/O board, which Alt RX is on.
JackRoute jackRoute(const BoardCapabilities& caps, const SkuUiProfile& sku,
                    RxJack jack, int bandTrxAnt, bool ioBoardFound = false);

/// The name on the radio's back panel, for example "EXT1", "XVTR IN", "RX2".
QString jackLabel(const SkuUiProfile& sku, RxJack jack);

/// The name used in settings, for example "RxOnly1". Never changes by model.
QString jackKey(RxJack jack);
std::optional<RxJack> jackFromKey(const QString& key);

/// Every jack the radio has, in back-panel order.
QList<RxJack> offeredJacks(const BoardCapabilities& caps, const SkuUiProfile& sku,
                           bool ioBoardFound = false);

/// The jack a band's Antenna Control row stands for: AlexController's
/// rxAnt (1 to 3) and rxOnlyAnt (0 to 5) for that band.
RxJack jackFromAlexBand(int rxAnt, int rxOnlyAnt);

} // namespace NereusSDR
