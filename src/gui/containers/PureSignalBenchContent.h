#pragma once
// =================================================================
// src/gui/containers/PureSignalBenchContent.h  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. The PureSignal Bench (PsForm) as
// container content: each item holds its own embedded copy of the bench.
// The Tools > PureSignal window is unchanged.
// =================================================================
// Modification history (NereusSDR):
//   2026-12-07 - Written for NereusSDR by Brian Sutton (W4KZO), with
//                 AI-assisted implementation via Anthropic Claude Code.
// =================================================================

#include "gui/NereusGuiExport.h"

#include <QWidget>

#include <functional>

namespace NereusSDR {

class ContainerContentRegistry;

namespace PureSignalBenchContent {

/// The content type. Deliberately not "applet:": workspace migration and
/// reset treat every "applet:" entry as a one-of-a-kind applet.
inline constexpr const char* kTypeId = "view:puresignal_bench";

/// Builds one live, embedded bench into `parent`. The caller (MainWindow)
/// wires it to the PureSignal coordinator and the IMD forwarding.
using LiveFactory = std::function<QWidget*(QWidget* parent)>;

/// Register the bench item. With no `live` factory (a session with no
/// radio model) the item is listed as unavailable. Previews and validation
/// get an inert placeholder: they never build a live bench.
NEREUS_GUI_EXPORT void registerContent(ContainerContentRegistry& registry,
                                       LiveFactory live);

} // namespace PureSignalBenchContent

} // namespace NereusSDR
