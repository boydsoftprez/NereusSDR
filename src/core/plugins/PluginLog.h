// =================================================================
// src/core/plugins/PluginLog.h  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. The receive plugin host's log
// category.
//
// Modification history (NereusSDR):
//   2026-12-19 - Created for the receive plugins plan (Task 3). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
// =================================================================

#pragma once

#include <QLoggingCategory>

// "nereus.plugins": loading, scanning and running receive plugins. Not in
// the Logging settings list (LogCategories.h says why a new row there is a
// UX change); QT_LOGGING_RULES reaches it.
Q_DECLARE_LOGGING_CATEGORY(lcPlugins)
