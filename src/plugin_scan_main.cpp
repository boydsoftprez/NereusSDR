// =================================================================
// src/plugin_scan_main.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. nereus-plugin-scan, the receive
// plugin scan helper: reads plugin modules in its own process so one that
// crashes cannot take NereusSDR down (design V10, plan Task 6). Protocol
// in src/core/plugins/PluginScan.h.
//
// Modification history (NereusSDR):
//   2026-12-23 - Passes Qt's arguments on. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-19 - Created for the receive plugins plan (Task 6). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
// =================================================================

#include "core/plugins/PluginScan.h"

#include <QCoreApplication>

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    return NereusSDR::PluginScan::runScanHelper(QCoreApplication::arguments().mid(1));
}
