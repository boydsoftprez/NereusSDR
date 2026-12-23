// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#pragma once
#include "gui/NereusGuiExport.h"
#include "gui/logbook/LogbookPanel.h"

#include <QHash>
#include <QPair>
#include <QPointer>

class QGridLayout;
class QLabel;
class QPushButton;

namespace NereusSDR {

class BeamMap;
class ContactInProgress;
class RotorCommandSink;
namespace RotorLink { class RotorModel; }

// The station in the contact in progress: who and where it is, what is in the
// log with it, and the way to turn the beam.
class NEREUS_GUI_EXPORT StationPanel final : public LogbookPanel {
public:
    // `rotor` turns the beam and `beam` says where it points. Null without one.
    StationPanel(ContactInProgress* contact, RotorCommandSink* rotor, QWidget* parent,
                 const RotorLink::RotorModel* beam = nullptr);
    QString id() const override { return QStringLiteral("station"); }
    QString title() const override;
    QSize usableMinimum() const override { return {250, 180}; }

protected:
    void showEvent(QShowEvent* event) override;

private:
    void refresh();
    void refreshMap();
    ContactInProgress* const m_contact;
    const QPointer<const RotorLink::RotorModel> m_rotor;
    BeamMap* m_map;
    QLabel* m_call;
    QLabel* m_name;
    QLabel* m_country;
    QLabel* m_place;
    QLabel* m_sentence;
    QLabel* m_empty;
    QPushButton* m_page;
    QWidget* m_body;
    QHash<QString, QPair<QLabel*, QLabel*>> m_details;
};

} // namespace NereusSDR
