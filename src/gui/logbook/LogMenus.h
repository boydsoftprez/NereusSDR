// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook window.
#pragma once

#include "core/logbook/LogTypes.h"
#include "gui/NereusGuiExport.h"

#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QVector>

class QMenu;
class QPushButton;
class QWidget;

namespace NereusSDR {

class LogbookAccess;
class LogbookLinks;
class LogTablePanel;
class PanelArea;

// Views, Import and Export at the end of the logbook window's buttons. Saved
// views are kept in the log.
class NEREUS_GUI_EXPORT LogMenus final : public QObject {
    Q_OBJECT
public:
    LogMenus(LogbookAccess* logbook, PanelArea* panels, LogbookLinks* links, QWidget* bar); // Adds itself to the bar's layout.

    void importFile(const QString& path);
    enum class What { All, Shown, Selected, Table };
    void exportTo(const QString& path, What what);
    // With the filters and the order of the Log panel. An earlier view with
    // this name is replaced.
    void saveView(const QString& name);

private:
    LogTablePanel* panel() const; // Here or in the main window. Null while it is not open.
    void readViews();
    void fillViews();
    void fillExport();
    void chooseFile(What what);
    void removeView(const QString& id);
    void tell(const QString& words, const QUuid& group = {});

    const QPointer<LogbookAccess> m_logbook;
    PanelArea* const m_panels;
    LogbookLinks* const m_links;
    QWidget* const m_bar;
    QMenu* m_viewsMenu;
    QMenu* m_exportMenu;
    QPushButton* m_import;
    QVector<QJsonObject> m_views;
    QString m_contest; // The newest in this copy of the log, for when no Core is there.
};

} // namespace NereusSDR
