// =================================================================
// src/core/plugins/PluginScan.h  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. Finding plugin modules and saying
// what is in them. Runs inside the scan helper (nereus-plugin-scan), never
// in the app or the Core, so a plugin that crashes while it is read takes
// down only the helper (design V10, plan Task 6).
//
// Helper protocol (stdout, one JSON object per line, UTF-8):
//   nereus-plugin-scan --list [--no-standard] [--extra <folder>]...
//       {"module": "<path>"}               every module found
//   nereus-plugin-scan --describe <module>
//       {"identifier": "vst3:<cid>", "name": ..., "vendor": ..., "path": ...}
//                                          one per audio effect
//       {"error": "<why>"}                 when the module cannot be read
// Exit code 0 when the run completed. A crash is the parent's to see.
//
// Modification history (NereusSDR):
//   2026-12-23 - runScanHelper takes Qt's arguments. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-19 - Created for the receive plugins plan (Task 6). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
// =================================================================

#pragma once

#include "core/plugins/AudioPlugin.h"

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVector>

namespace NereusSDR::PluginScan {

// Modules in the VST 3 SDK's standard folders for this OS
// (public.sdk/source/vst/hosting/module.h:161).
QStringList standardModules();

// Modules under one folder: every entry named *.vst3, a bundle or a file,
// without looking inside a bundle.
QStringList modulesInFolder(const QString& folder);

// The audio effects in one module, read from its moduleinfo.json when it
// has one (no plugin code runs), else by loading it. Instruments are left
// out: receive audio has nothing to play them.
QVector<PluginDescriptor> describeModule(const QString& modulePath, QString* error);

// The helper protocol's lines.
QByteArray moduleLine(const QString& modulePath);
QByteArray descriptorLine(const PluginDescriptor& d);
QByteArray errorLine(const QString& error);

// Reading a line back. Returns false for a line that is none of them.
struct Line {
    enum class Kind { Module, Descriptor, Error } kind{Kind::Error};
    QString module;
    PluginDescriptor descriptor;
    QString error;
};
bool parseLine(const QByteArray& line, Line* out);

// The helper's main(): the arguments above, without the program's name.
// From QCoreApplication::arguments(): argv on Windows is in the system code
// page, which cannot hold every path.
int runScanHelper(const QStringList& args);

} // namespace NereusSDR::PluginScan
