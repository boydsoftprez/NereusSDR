// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#pragma once
#include "gui/NereusGuiExport.h"
#include "gui/logbook/LogbookPanel.h"

class QHBoxLayout;
class QPushButton;

namespace NereusSDR {

class ContactEntry;
class ContactInProgress;
class RotorCommandSink;

// Where a contact is entered.
class NEREUS_GUI_EXPORT NewContactPanel final : public LogbookPanel {
public:
    // `rotor` is null without one.
    NewContactPanel(ContactInProgress* contact, RotorCommandSink* rotor, QWidget* parent);
    QString id() const override { return QStringLiteral("new"); }
    QString title() const override;
    QSize usableMinimum() const override { return {290, 300}; }

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    ContactEntry* m_entry;
    QHBoxLayout* m_second; // For the last two buttons, when one row is too narrow.
    QPushButton* m_next;
    QPushButton* m_spot;
};

} // namespace NereusSDR
