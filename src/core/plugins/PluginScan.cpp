// =================================================================
// src/core/plugins/PluginScan.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. See PluginScan.h. SDK calls are
// cited by the SDK file and line they are declared at
// (third_party/vst3sdk, v3.8.1_build_84).
//
// Modification history (NereusSDR):
//   2026-12-23 - runScanHelper takes Qt's arguments. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-19 - Created for the receive plugins plan (Task 6). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
// =================================================================

#include "core/plugins/PluginScan.h"

#include "core/plugins/Vst3Plugin.h"

#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "public.sdk/source/vst/hosting/module.h"
#include "public.sdk/source/vst/moduleinfo/moduleinfoparser.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

#include <cstdio>
#include <sstream>

namespace NereusSDR::PluginScan {

namespace {

bool isInstrument(const QStringList& subCategories)
{
    for (const QString& sub : subCategories) {
        if (sub.compare(QStringLiteral("Instrument"), Qt::CaseInsensitive) == 0) {
            return true;
        }
    }
    return false;
}

QStringList splitSubCategories(const std::string& joined)
{
    return QString::fromStdString(joined).split(QLatin1Char('|'), Qt::SkipEmptyParts);
}

void writeLine(const QByteArray& line)
{
    std::fwrite(line.constData(), 1, static_cast<size_t>(line.size()), stdout);
    std::fputc('\n', stdout);
    std::fflush(stdout);
}

QByteArray compact(const QJsonObject& o)
{
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

} // namespace

QStringList standardModules()
{
    QStringList out;
    for (const std::string& path : VST3::Hosting::Module::getModulePaths()) {
        out << QString::fromStdString(path);
    }
    return out;
}

QStringList modulesInFolder(const QString& folder)
{
    QStringList out;
    if (folder.isEmpty() || !QFileInfo(folder).isDir()) {
        return out;
    }
    QStringList pending{folder};
    while (!pending.isEmpty()) {
        const QDir dir(pending.takeFirst());
        const QFileInfoList entries = dir.entryInfoList(
            QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot | QDir::Readable, QDir::Name);
        for (const QFileInfo& entry : entries) {
            if (entry.fileName().endsWith(QStringLiteral(".vst3"), Qt::CaseInsensitive)) {
                out << QDir::cleanPath(entry.absoluteFilePath());
            } else if (entry.isDir() && !entry.isSymLink()) {
                pending << entry.absoluteFilePath();
            }
        }
    }
    return out;
}

QVector<PluginDescriptor> describeModule(const QString& modulePath, QString* error)
{
    QVector<PluginDescriptor> out;
    const std::string path = modulePath.toStdString();

    // moduleinfo.json: read without loading code (module.h:164,
    // moduleinfo/moduleinfoparser.h:35).
    if (auto infoPath = VST3::Hosting::Module::getModuleInfoPath(path)) {
        QFile file(QString::fromStdString(*infoPath));
        if (file.open(QIODevice::ReadOnly)) {
            const QByteArray json = file.readAll();
            std::ostringstream parseErrors;
            auto info = Steinberg::ModuleInfoLib::parseJson(
                std::string_view(json.constData(), static_cast<size_t>(json.size())), &parseErrors);
            if (info) {
                for (const auto& cls : info->classes) {
                    QStringList subs;
                    for (const std::string& s : cls.subCategories) {
                        subs << QString::fromStdString(s);
                    }
                    if (cls.category != kVstAudioEffectClass || isInstrument(subs)) {
                        continue;
                    }
                    PluginDescriptor d;
                    d.identifier = Vst3Plugin::identifierFor(QString::fromStdString(cls.cid));
                    d.name = QString::fromStdString(cls.name);
                    d.vendor = QString::fromStdString(
                        cls.vendor.empty() ? info->factoryInfo.vendor : cls.vendor);
                    d.format = QStringLiteral("VST3");
                    d.path = modulePath;
                    out.push_back(d);
                }
                return out;
            }
            // A broken moduleinfo.json: fall back to loading the module.
        }
    }

    std::string loadError;
    auto module = VST3::Hosting::Module::create(path, loadError);   // module.h:160
    if (!module) {
        if (error != nullptr) {
            *error = loadError.empty() ? QStringLiteral("could not be loaded")
                                       : QString::fromStdString(loadError);
        }
        return out;
    }
    for (const auto& cls : module->getFactory().classInfos()) {   // module.h:124
        const QStringList subs = splitSubCategories(cls.subCategoriesString());
        if (cls.category() != kVstAudioEffectClass || isInstrument(subs)) {
            continue;
        }
        PluginDescriptor d;
        d.identifier = Vst3Plugin::identifierFor(QString::fromStdString(cls.ID().toString()));
        d.name = QString::fromStdString(cls.name());
        d.vendor = QString::fromStdString(cls.vendor());
        d.format = QStringLiteral("VST3");
        d.path = modulePath;
        out.push_back(d);
    }
    return out;
}

QByteArray moduleLine(const QString& modulePath)
{
    return compact(QJsonObject{{QStringLiteral("module"), modulePath}});
}

QByteArray descriptorLine(const PluginDescriptor& d)
{
    return compact(QJsonObject{{QStringLiteral("identifier"), d.identifier},
                               {QStringLiteral("name"), d.name},
                               {QStringLiteral("vendor"), d.vendor},
                               {QStringLiteral("path"), d.path}});
}

QByteArray errorLine(const QString& error)
{
    return compact(QJsonObject{{QStringLiteral("error"), error}});
}

bool parseLine(const QByteArray& line, Line* out)
{
    const QJsonDocument doc = QJsonDocument::fromJson(line.trimmed());
    if (!doc.isObject() || out == nullptr) {
        return false;
    }
    const QJsonObject o = doc.object();
    if (o.contains(QStringLiteral("module"))) {
        out->kind = Line::Kind::Module;
        out->module = o.value(QStringLiteral("module")).toString();
        return !out->module.isEmpty();
    }
    if (o.contains(QStringLiteral("identifier"))) {
        out->kind = Line::Kind::Descriptor;
        out->descriptor.identifier = o.value(QStringLiteral("identifier")).toString();
        out->descriptor.name = o.value(QStringLiteral("name")).toString();
        out->descriptor.vendor = o.value(QStringLiteral("vendor")).toString();
        out->descriptor.path = o.value(QStringLiteral("path")).toString();
        out->descriptor.format = QStringLiteral("VST3");
        return !out->descriptor.identifier.isEmpty();
    }
    if (o.contains(QStringLiteral("error"))) {
        out->kind = Line::Kind::Error;
        out->error = o.value(QStringLiteral("error")).toString();
        return true;
    }
    return false;
}

int runScanHelper(const QStringList& args)
{
    if (args.value(0) == QStringLiteral("--describe") && args.size() == 2) {
        QString error;
        const auto descriptors = describeModule(args.at(1), &error);
        for (const PluginDescriptor& d : descriptors) {
            writeLine(descriptorLine(d));
        }
        if (descriptors.isEmpty() && !error.isEmpty()) {
            writeLine(errorLine(error));
        }
        return 0;
    }
    if (args.value(0) == QStringLiteral("--list")) {
        bool standard = true;
        QStringList folders;
        for (int i = 1; i < args.size(); ++i) {
            if (args.at(i) == QStringLiteral("--no-standard")) {
                standard = false;
            } else if (args.at(i) == QStringLiteral("--extra") && i + 1 < args.size()) {
                folders << args.at(++i);
            } else {
                return 2;
            }
        }
        QSet<QString> seen;
        QStringList modules = standard ? standardModules() : QStringList{};
        for (const QString& folder : folders) {
            modules << modulesInFolder(folder);
        }
        for (const QString& m : modules) {
            const QString clean = QDir::cleanPath(m);
            if (!seen.contains(clean)) {
                seen.insert(clean);
                writeLine(moduleLine(clean));
            }
        }
        return 0;
    }
    std::fputs("usage: nereus-plugin-scan --list [--no-standard] [--extra <folder>]...\n"
               "       nereus-plugin-scan --describe <module>\n",
               stderr);
    return 2;
}

} // namespace NereusSDR::PluginScan
