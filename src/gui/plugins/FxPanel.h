// =================================================================
// src/gui/plugins/FxPanel.h  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. The FX button's quick controls (the
// right-click panel, design 4.8): the plugin's name and maker, Change and
// Remove, Open window, one control per plugin parameter with the plugin's
// own wording for its value, and its delay. Built into a DspParamPopup as
// the NR buttons' quick controls are.
//
// Plan Task 8. Main thread only.
//
// Modification history (NereusSDR):
//   2026-12-19 - Created for the receive plugins plan (Task 8). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
//   2026-12-21 - Receive plugins phase 2: the controls work in a remote window.
//                 Brian Sutton (W4KZO), AI-assisted via Anthropic
//                 Claude Code.
// =================================================================

#pragma once

#include "core/plugins/PluginListSource.h"

#include <functional>

class QWidget;

namespace NereusSDR {

class DspParamPopup;
class RadioModel;
class SliceModel;

namespace FxPanel {

// The most plugin parameters shown as controls; the rest are in the
// plugin's own window.
constexpr int kMaxControls = kMaxPluginControls;
// Slider resolution for a plugin's 0..1 values.
constexpr int kSliderSteps = 1000;
// Remote window: after a control was moved here, the Core's older values
// for it are not taken back for this long.
constexpr int kEchoHoldMs = 1000;

// Fills popup for slice. openChooser lets the operator pick a plugin;
// openSetup goes to Setup's plugin page. finalize() is called here.
void populate(DspParamPopup* popup, RadioModel* model, SliceModel* slice,
              std::function<void()> openChooser, std::function<void()> openSetup);

} // namespace FxPanel

} // namespace NereusSDR
