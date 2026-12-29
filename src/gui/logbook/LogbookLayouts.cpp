// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook window.
#include "LogbookLayouts.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QVector>

namespace NereusSDR::LogbookLayouts {
namespace {

struct Panel {
    const char* id;
    const char* title;
};
constexpr Panel kPanels[] = {
    {"new", QT_TRANSLATE_NOOP("Logbook", "New contact")},
    {"station", QT_TRANSLATE_NOOP("Logbook", "Callsign and QRZ")},
    {"log", QT_TRANSLATE_NOOP("Logbook", "Log")},
    {"map", QT_TRANSLATE_NOOP("Logbook", "Map")},
    {"onAir", QT_TRANSLATE_NOOP("Logbook", "On the air")},
    {"bandMap", QT_TRANSLATE_NOOP("Logbook", "Band map")},
    {"awards", QT_TRANSLATE_NOOP("Logbook", "Awards")},
    {"stats", QT_TRANSLATE_NOOP("Logbook", "Statistics")},
    {"contest", QT_TRANSLATE_NOOP("Logbook", "Contest")},
    {"parks", QT_TRANSLATE_NOOP("Logbook", "Parks and summits")},
    {"confirmations", QT_TRANSLATE_NOOP("Logbook", "Confirmations")},
    {"checkLog", QT_TRANSLATE_NOOP("Logbook", "Check log")},
    {"sync", QT_TRANSLATE_NOOP("Logbook", "Sync and history")},
    {"alerts", QT_TRANSLATE_NOOP("Logbook", "Alerts")},
    {"wsjtx", QT_TRANSLATE_NOOP("Logbook", "WSJT-X")},
    {"locations", QT_TRANSLATE_NOOP("Logbook", "Your station locations")},
    {"backups", QT_TRANSLATE_NOOP("Logbook", "Backups")},
    {"qrzLogbook", QT_TRANSLATE_NOOP("Logbook", "Your QRZ logbook")},
};

// Shares of the window's width, and of the column's height.
struct Place {
    const char* id;
    int height;
};
struct Column {
    int width;
    QVector<Place> panels;
};
struct Layout {
    const char* name;
    QVector<Column> columns;
};

const QVector<Layout>& layouts()
{
    static const QVector<Layout> all{
        {"Operate", {{25, {{"new", 46}, {"station", 54}}}, {53, {{"map", 56}, {"log", 44}}},
                     {22, {{"onAir", 56}, {"bandMap", 44}}}}},
        {"Map", {{79, {{"map", 100}}}, {21, {{"station", 100}}}}},
        {"Digital", {{30, {{"wsjtx", 100}}}, {44, {{"map", 50}, {"log", 50}}}, {26, {{"station", 100}}}}},
        {"DX chase", {{29, {{"new", 46}, {"station", 54}}}, {27, {{"onAir", 60}, {"alerts", 40}}},
                      {44, {{"map", 44}, {"awards", 56}}}}},
        {"Contest", {{31, {{"new", 46}, {"contest", 54}}}, {42, {{"log", 62}, {"map", 38}}},
                     {27, {{"bandMap", 100}}}}},
        {"Parks and summits", {{31, {{"new", 50}, {"parks", 50}}}, {42, {{"map", 50}, {"log", 50}}},
                               {27, {{"station", 100}}}}},
        {"Review", {{66, {{"log", 50}, {"checkLog", 50}}}, {34, {{"station", 100}}}}},
        {"Awards", {{66, {{"awards", 100}}}, {34, {{"confirmations", 100}}}}},
        {"Stats", {{100, {{"stats", 100}}}}},
        {"Sync", {{62, {{"sync", 100}}}, {38, {{"qrzLogbook", 44}, {"backups", 56}}}}},
    };
    return all;
}

} // namespace

QStringList names()
{
    QStringList out;
    for (const Layout& layout : layouts()) { out.append(QString::fromLatin1(layout.name)); }
    return out;
}

QJsonObject arrangement(const QString& name)
{
    for (const Layout& layout : layouts()) {
        if (name != QLatin1String(layout.name)) { continue; }
        QJsonArray columns;
        for (const Column& column : layout.columns) {
            QJsonArray panels;
            for (const Place& place : column.panels) {
                panels.append(QJsonObject{{"id", QString::fromLatin1(place.id)}, {"height", place.height}});
            }
            columns.append(QJsonObject{{"width", column.width}, {"panels", panels}});
        }
        return {{"columns", columns}};
    }
    return {};
}

QStringList panelIds()
{
    QStringList out;
    for (const Panel& panel : kPanels) { out.append(QString::fromLatin1(panel.id)); }
    return out;
}

QString panelTitle(const QString& id)
{
    for (const Panel& panel : kPanels) {
        if (id == QLatin1String(panel.id)) { return QCoreApplication::translate("Logbook", panel.title); }
    }
    return {};
}

} // namespace NereusSDR::LogbookLayouts
