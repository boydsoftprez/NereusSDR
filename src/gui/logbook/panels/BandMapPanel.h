// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#pragma once
#include "SpotLook.h"
#include "gui/NereusGuiExport.h"
#include "gui/logbook/LogbookPanel.h"

#include <QPoint>

#include <optional>

class QLabel;
class QPushButton;

namespace NereusSDR {

class ContactInProgress;
class LiveSpots;

// The band around the radio's frequency, with the stations spotted there.
//
// Setting: Logbook/BandMap/Span, in kHz to each side.
class NEREUS_GUI_EXPORT BandMapPanel final : public LogbookPanel {
public:
    using Tune = std::function<QString(double hz)>; // Returns why not.
    BandMapPanel(LiveSpots* spots, ContactInProgress* contact, GoToSpot go, Tune tune, QWidget* parent);
    QString id() const override { return QStringLiteral("bandMap"); }
    QString title() const override;
    QSize usableMinimum() const override { return {200, 150}; }

    // Where a station's callsign is drawn in this panel now. For a test.
    std::optional<QPoint> placeOf(const QString& call) const;

private:
    class Scale;
    void setSpan(int khz);
    void refresh();
    void sayCount();

    LiveSpots* const m_spots;
    ContactInProgress* const m_contact;
    Scale* m_scale;
    QLabel* m_words;
    QPushButton* m_closer;
    QPushButton* m_wider;
};

} // namespace NereusSDR
