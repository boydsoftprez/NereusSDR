// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original Wavelog settings.
#pragma once

#include "gui/SetupPage.h"

namespace NereusSDR {
class WavelogSync;

class WavelogPage final : public SetupPage {
public:
    explicit WavelogPage(WavelogSync* sync, QWidget* parent = nullptr);
};
} // namespace NereusSDR
