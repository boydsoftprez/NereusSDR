// no-port-check: NereusSDR-original multi-needle adaptations of our SMeterWidget menu.
// Modification history (NereusSDR):
//   2026-12-16 - J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
#pragma once

#include "gui/meters/MeterPoller.h"
#include "gui/VintageMeterFace.h"

namespace NereusSDR::AnanDial {

struct TxChoice {
    int binding;
    const char* title;
    const char* unit;
    int decimals;
};

// Same TX sources and precision as SMeterDialContent and SMeterWidget::txReadout.
// The inset is independent of which group of analog pointers is visible.
inline constexpr TxChoice kTxChoices[] = {
    {MeterBinding::TxPower, "Power", " W", 0},
    {MeterBinding::TxSwr, "SWR", "", 1},
    {MeterBinding::TxMic, "Level", " dB", 0},
    {MeterBinding::TxComp, "Compression", " dB", 0},
    {MeterBinding::TxAlcGain, "ALC Compression", " dB", 0},
    {MeterBinding::TxAlcGroup, "ALC Group", " dB", 0},
    {MeterBinding::HwVolts, "Volts", " V", 1},
    {MeterBinding::HwAmps, "Amps", " A", 1},
};

inline const TxChoice* txChoice(int binding)
{
    for (const auto& choice : kTxChoices) {
        if (choice.binding == binding) { return &choice; }
    }
    return nullptr;
}

inline bool validDecay(int rate) { return rate == 20 || rate == 10 || rate == 5; }

inline constexpr int kOriginal = -1;
inline constexpr int kFlat = -2;
inline bool validTheme(int index)
{
    return index >= kFlat && index < VintageMeterFace::themeCount();
}

} // namespace NereusSDR::AnanDial
