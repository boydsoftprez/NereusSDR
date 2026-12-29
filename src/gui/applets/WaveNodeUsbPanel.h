// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original accessory view.
// 2026-12-25 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
#pragma once

#include "gui/NereusGuiExport.h"
class QWidget;

namespace NereusSDR {
class WaveNodeUsb;

// Picks the WaveNode to read. In a window onto a remote Core the meter can be
// plugged into either computer.
NEREUS_GUI_EXPORT QWidget* waveNodeUsbPanel(WaveNodeUsb* input, bool remoteWindow, QWidget* parent);
} // namespace NereusSDR
