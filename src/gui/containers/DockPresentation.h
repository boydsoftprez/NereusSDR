// no-port-check: Original NereusSDR workspace presentation. No ported code.
// Modification history (NereusSDR):
//   2026-12-13 - Dock fit and optional applet groups by J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
#pragma once

#include "ContainerDocument.h"
#include <QCoreApplication>

namespace NereusSDR::DockPresentation {

inline QString defaultGroup(const ContentEntry& entry)
{
    const auto& type = entry.typeId;
    if (type == "applet:TX") { return QStringLiteral("TX"); }
    if (type == "applet:roundtable" || type == "applet:roundtable_controls") {
        return QStringLiteral("Roundtable");
    }
    if (type == "applet:RADE" || type == "applet:qrz" || type == "applet:recordings") {
        return QCoreApplication::translate("DockPresentation", "More");
    }
    return entry.name.trimmed().isEmpty() ? type.mid(7) : entry.name.trimmed();
}

inline QString group(const ContentEntry& entry)
{
    const QString custom = entry.extensions.value("tabGroup").toString().trimmed();
    return custom.isEmpty() ? defaultGroup(entry) : custom;
}

inline QStringList groups(const ContainerDocument& document)
{
    QStringList names;
    for (const auto& entry : document.contents) {
        if (entry.visible && entry.typeId.startsWith("applet:")) {
            const QString name = group(entry);
            if (!names.contains(name)) { names.append(name); }
        }
    }
    const QString more = QCoreApplication::translate("DockPresentation", "More");
    if (names.removeOne(more)) { names.append(more); }
    return names;
}

} // namespace NereusSDR::DockPresentation
