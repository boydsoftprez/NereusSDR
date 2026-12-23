// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#pragma once
#include "gui/NereusGuiExport.h"
#include "gui/logbook/LogbookPanel.h"

class QLabel;
class QPushButton;
class QVBoxLayout;

namespace NereusSDR {

class WsjtxLogging;

// Whether WSJT-X is heard, the contacts from it that wait for the operator, and
// those that went into the log.
class NEREUS_GUI_EXPORT WsjtxPanel final : public LogbookPanel {
public:
    WsjtxPanel(WsjtxLogging* logging, QWidget* parent);
    QString id() const override { return QStringLiteral("wsjtx"); }
    QString title() const override;
    QSize usableMinimum() const override { return {250, 180}; }

protected:
    void showEvent(QShowEvent* event) override;

private:
    void refresh();
    void drawHeld();
    void drawLogged();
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
    QString m_heldNow, m_loggedNow; // What the two lists show.
};

} // namespace NereusSDR
