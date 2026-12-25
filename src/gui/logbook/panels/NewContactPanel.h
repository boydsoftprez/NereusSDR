// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#pragma once
#include "SpotLook.h"
#include "gui/NereusGuiExport.h"
#include "gui/logbook/LogbookPanel.h"

class QHBoxLayout;
class QLabel;
class QPushButton;

namespace NereusSDR {

class ContactEntry;
class ContactInProgress;
class LiveSpots;
class RotorCommandSink;

// Where a contact is entered.
class NEREUS_GUI_EXPORT NewContactPanel final : public LogbookPanel {
public:
    // `rotor` is null without one.
    NewContactPanel(ContactInProgress* contact, RotorCommandSink* rotor, QWidget* parent);
    // What Next needed goes by. Without it the button is off.
    void setSpots(LiveSpots* spots, GoToSpot go);
    // Opens the dialog that sends a spot. Without it that button is off.
    void setSpotting(std::function<void()> open);
    QString id() const override { return QStringLiteral("new"); }
    QString title() const override;
    QSize usableMinimum() const override { return {290, 328}; } // With Log contact in sight.

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    void refreshNext();
    ContactInProgress* const m_contact;
    LiveSpots* m_spots{nullptr};
    GoToSpot m_go;
    std::function<void()> m_openSpot;
    ContactEntry* m_entry;
    QHBoxLayout* m_second; // For the last two buttons, when one row is too narrow.
    QPushButton* m_next;
    QPushButton* m_spot;
    QLabel* m_notes; // Why a button is off.
};

} // namespace NereusSDR
