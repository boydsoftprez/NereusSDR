// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#pragma once
#include "SpotLook.h"
#include "gui/NereusGuiExport.h"
#include "gui/logbook/LogbookPanel.h"

#include <QTimer>

class QBoxLayout;
class QComboBox;
class QLabel;
class QListView;
class QModelIndex;

namespace NereusSDR {

class ContactInProgress;
class LiveSpots;

// The stations that are spotted, with what the log needs most first.
//
// Settings: Logbook/OnAir/Show and Logbook/OnAir/Band.
class NEREUS_GUI_EXPORT OnAirPanel final : public LogbookPanel {
public:
    OnAirPanel(LiveSpots* spots, ContactInProgress* contact, GoToSpot go, QWidget* parent);
    QString id() const override { return QStringLiteral("onAir"); }
    QString title() const override;
    QSize usableMinimum() const override { return {200, 150}; }

protected:
    void showEvent(QShowEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    class Rows;
    class Painter;
    void refresh();
    void choose(const QModelIndex& at);

    LiveSpots* const m_spots;
    const GoToSpot m_go;
    QBoxLayout* m_picks;
    QComboBox* m_show;
    QComboBox* m_band;
    QListView* m_list;
    Rows* m_rows;
    QLabel* m_words;
    QString m_refused;
    QTimer m_ageTimer;
};

} // namespace NereusSDR
