// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original accessory view.
// 2026-12-12 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
#pragma once

#include "gui/NereusGuiExport.h"
class QMenu;
class QWidget;

namespace NereusSDR {
class ContainerContentRegistry;
class HfAutoMonitor;

NEREUS_GUI_EXPORT QWidget* hfAutoPanel(HfAutoMonitor* input, bool controls, QWidget* parent);
void registerHfAutoTools(QMenu* menu, HfAutoMonitor* input, QWidget* parent);
void registerHfAutoMeter(ContainerContentRegistry& registry, HfAutoMonitor* input);
} // namespace NereusSDR
