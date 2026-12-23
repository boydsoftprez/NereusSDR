// =================================================================
// src/core/RxJack.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. See RxJack.h for the rationale and
// Modification history block.
//
// =================================================================

#include "core/RxJack.h"

#include "core/BoardCapabilities.h"
#include "core/SkuUiProfile.h"
#include "core/accessories/AlexController.h"

#include <array>

namespace NereusSDR {

namespace {

struct JackName {
    RxJack      jack;
    const char* key;
};

// Back-panel order, which is also the order the menus list them in.
constexpr std::array<JackName, 9> kJacks{{
    {RxJack::SameAsIfBand, "SameAsIfBand"},
    {RxJack::Ant1,         "Ant1"},
    {RxJack::Ant2,         "Ant2"},
    {RxJack::Ant3,         "Ant3"},
    {RxJack::RxOnly1,      "RxOnly1"},
    {RxJack::RxOnly2,      "RxOnly2"},
    {RxJack::XvtrIn,       "XvtrIn"},
    {RxJack::Rx2,          "Rx2"},
    {RxJack::Hl2AltRx,     "Hl2AltRx"},
}};

constexpr int kFirstAdc  = 0;
constexpr int kSecondAdc = 1;

// AlexController's rxOnlyAnt values.
constexpr int kRxOnlyNone = 0;
constexpr int kRxOnly1    = 1;
constexpr int kRxOnly2    = 2;
constexpr int kRxOnlyXvtr = 3;

// The ADC a receive-only input is on. This is the rule Protocol 2 already
// follows (P2CodecOrionMkII::applyDdcAssignment): on the boards with two
// ADCs an input named EXT1 or EXT2 is on the second ADC, and BYPS is on the
// first. Boards with one ADC have only the first. PENDING HARDWARE CHECK 1:
// a bench test on a 7000DLE decides whether EXT1 and EXT2 really belong on
// the second ADC.
int rxOnlyAdc(const BoardCapabilities& caps, const QString& label)
{
    const bool ext = label == QLatin1String("EXT1") || label == QLatin1String("EXT2");
    return (ext && caps.adcCount == 2) ? kSecondAdc : kFirstAdc;
}

JackRoute antRoute(const BoardCapabilities& caps, int ant)
{
    // A board with no antenna relays has one antenna jack, always connected.
    const bool offered = caps.hasAlex ? ant <= caps.antennaInputCount : ant == 1;
    return offered ? JackRoute{kFirstAdc, ant, kRxOnlyNone, true} : JackRoute{};
}

JackRoute rxOnlyRoute(const BoardCapabilities& caps, const QString& label,
                      int bandTrxAnt, int rxOnlyAnt)
{
    if (!caps.hasAlex || caps.rxOnlyAntennaCount < 2) {
        return {};
    }
    return {rxOnlyAdc(caps, label), bandTrxAnt, rxOnlyAnt, true};
}

} // namespace

JackRoute jackRoute(const BoardCapabilities& caps, const SkuUiProfile& sku,
                    RxJack jack, int bandTrxAnt, bool ioBoardFound)
{
    switch (jack) {
    case RxJack::Ant1:
        return antRoute(caps, 1);
    case RxJack::Ant2:
        return antRoute(caps, 2);
    case RxJack::Ant3:
        return antRoute(caps, 3);
    case RxJack::RxOnly1:
        return rxOnlyRoute(caps, sku.rxOnlyLabels[0], bandTrxAnt, kRxOnly1);
    case RxJack::RxOnly2:
        return rxOnlyRoute(caps, sku.rxOnlyLabels[1], bandTrxAnt, kRxOnly2);
    case RxJack::XvtrIn:
        if (caps.xvtrJackCount != 1) {
            return {};
        }
        return {kFirstAdc, bandTrxAnt, kRxOnlyXvtr, true};
    case RxJack::Rx2:
        // The filter chain count, not adcCount: the 100D and 200D report two
        // ADCs but have no second set of receive filters.
        if (caps.rxFilterChainCount != 2) {
            return {};
        }
        return {kSecondAdc, 0, kRxOnlyNone, true};
    case RxJack::Hl2AltRx:
        // Switched by the I/O board, on the first of its receive-only inputs:
        // From mi0bot HPSDR/Alex.cs:366-370 [v2.10.3.13-beta2] rx_only_ant = 1
        // Offered with the board alone (xvtr.cs:6054-6056).
        // MI0BOT: Make Alt rx option available only for the HL2 with I/O Board
        // MI0BOT: Alt RX has been requested or TX and Rx are not the same
        if (!caps.hasIoBoardHl2 || !ioBoardFound) {
            return {};
        }
        return {kFirstAdc, bandTrxAnt, kRxOnly1, true};
    case RxJack::SameAsIfBand:  // resolved to the IF band's jack first
        return {};
    }
    return {};
}

QString jackLabel(const SkuUiProfile& sku, RxJack jack)
{
    switch (jack) {
    case RxJack::SameAsIfBand: return QStringLiteral("Same as the IF band");
    case RxJack::Ant1:         return QStringLiteral("ANT1");
    case RxJack::Ant2:         return QStringLiteral("ANT2");
    case RxJack::Ant3:         return QStringLiteral("ANT3");
    case RxJack::RxOnly1:      return sku.rxOnlyLabels[0];
    case RxJack::RxOnly2:      return sku.rxOnlyLabels[1];
    case RxJack::XvtrIn:       return QStringLiteral("XVTR IN");
    case RxJack::Rx2:          return QStringLiteral("RX2");
    case RxJack::Hl2AltRx:     return QStringLiteral("Alt RX");
    }
    return {};
}

QString jackKey(RxJack jack)
{
    for (const JackName& entry : kJacks) {
        if (entry.jack == jack) {
            return QLatin1String(entry.key);
        }
    }
    return {};
}

std::optional<RxJack> jackFromKey(const QString& key)
{
    for (const JackName& entry : kJacks) {
        if (key == QLatin1String(entry.key)) {
            return entry.jack;
        }
    }
    return std::nullopt;
}

QList<RxJack> offeredJacks(const BoardCapabilities& caps, const SkuUiProfile& sku,
                           bool ioBoardFound)
{
    QList<RxJack> out;
    for (const JackName& entry : kJacks) {
        // Whether a jack is offered does not depend on the band's ANT.
        if (jackRoute(caps, sku, entry.jack, 1, ioBoardFound).offered) {
            out.append(entry.jack);
        }
    }
    return out;
}

RxJack jackFromAlexBand(int rxAnt, int rxOnlyAnt)
{
    switch (AlexController::rxOnlyLabelSlot(rxOnlyAnt)) {
    case 0:  return RxJack::RxOnly1;
    case 1:  return RxJack::RxOnly2;
    case 2:  return RxJack::XvtrIn;
    default: break;
    }
    switch (rxAnt) {
    case 2:  return RxJack::Ant2;
    case 3:  return RxJack::Ant3;
    default: return RxJack::Ant1;
    }
}

} // namespace NereusSDR
