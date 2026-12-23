// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#pragma once
#include "gui/NereusGuiExport.h"
#include "gui/logbook/LogbookPanel.h"
#include "gui/logbook/panels/SpotLook.h"

#include <QPointer>
#include <QVector>

class QLabel;
class QPushButton;
class QVBoxLayout;

namespace NereusSDR {

class LiveSpots;
class WsjtxLogging;

// Whether WSJT-X is heard, the contacts from it that wait for the operator, and
// those that went into the log. Also who is on the air with FT8 and still needed.
class NEREUS_GUI_EXPORT WsjtxPanel final : public LogbookPanel {
public:
    WsjtxPanel(WsjtxLogging* logging, QWidget* parent);
    QString id() const override { return QStringLiteral("wsjtx"); }
    QString title() const override;
    QSize usableMinimum() const override { return {250, 180}; }
    void setSpots(LiveSpots* spots, GoToSpot go); // Neither is owned.
    static constexpr int kMostNeeded = 8;

protected:
    void showEvent(QShowEvent* event) override;

private:
    void refresh();
    void drawHeld();
    void drawLogged();
    void drawNeeded();
    class NeededRow;
    WsjtxLogging* const m_logging;
    QLabel* m_status;
    QLabel* m_help;
    QPushButton* m_listen;
    QPushButton* m_automatic;
    QLabel* m_notice;
    QLabel* m_heldTitle;
    QWidget* m_held{nullptr}; // Made again when what is in it changes.
    QLabel* m_loggedTitle;
    QWidget* m_logged{nullptr};
    QVBoxLayout* m_column;
    QPointer<LiveSpots> m_spots;
    GoToSpot m_go;
    QLabel* m_neededTitle;
    QLabel* m_refused; // Why the last press on a station did nothing.
    QLabel* m_neededNone;
    QVector<NeededRow*> m_needed;
    QString m_heldNow, m_loggedNow; // What the two lists show.
};

} // namespace NereusSDR
