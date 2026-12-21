// =================================================================
// src/core/plugins/PluginListSource.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. See PluginListSource.h.
//
// Modification history (NereusSDR):
//   2026-12-21 - Created for receive plugins phase 2 (remote control).
//                 Brian Sutton (W4KZO), AI-assisted via Anthropic Claude
//                 Code.
// =================================================================

#include "core/plugins/PluginListSource.h"

namespace NereusSDR {

PluginListSource::PluginListSource(QObject* parent) : QObject(parent) {}
PluginListSource::~PluginListSource() = default;

} // namespace NereusSDR
