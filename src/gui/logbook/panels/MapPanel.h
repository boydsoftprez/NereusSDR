// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original map panel of the station logbook.
#pragma once

#include "core/logbook/LogTypes.h"
#include "gui/NereusGuiExport.h"
#include "gui/logbook/LogbookPanel.h"
#include "gui/logbook/panels/MapCanvas.h"
#include "gui/logbook/panels/SpotLook.h"

#include <QHash>
#include <QPointer>
#include <QTimer>

#include <functional>
#include <optional>

class QLabel;
class QPushButton;

namespace NereusSDR {

class LiveSpots;
class LogbookAccess;
class LogbookWorker;

// Where the contacts are: the world or beam headings, with paths, grid
// squares, day and night and live spots. The log adds the contacts up by place
// on its own thread, so the panel never holds them one by one. Nothing here
// runs while the panel is hidden.
//
// Settings: Logbook/Map/BeamHeadings, Paths, GridSquares, DayAndNight, Spots
// and ColorByConfirmed.
class NEREUS_GUI_EXPORT MapPanel final : public LogbookPanel {
    Q_OBJECT
public:
    // `now` gives the time for day and night.
    explicit MapPanel(LogbookAccess* logbook, QWidget* parent = nullptr, std::function<QDateTime()> now = {});
    ~MapPanel() override;

    QString id() const override;
    QString title() const override;
    QSize usableMinimum() const override { return {300, 220}; }

    // The rings, ranked as in every other panel, and what a click on one does.
    void setSpots(LiveSpots* spots, GoToSpot go);

    // Only these contacts. All of them until this is called.
    void showContacts(const LogFilter& filter) override;
    void showChosen(const QVector<QUuid>& contacts) override { select(contacts); }
    // Marks contacts, as when they are chosen in another panel. Not more than
    // kMostChosen are marked.
    void select(const QVector<QUuid>& contacts);
    void revealChosen(); // Moves the map when none of them can be seen.
    static constexpr int kMostChosen = 60;
    static constexpr int kMostListed = 500;

    MapCanvas* canvas() const { return m_canvas; }

signals:
    // The operator picked this contact on the map. Null for none.
    void contactSelected(const QUuid& uid);

protected:
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    class Strip;

    QPushButton* addButton(const QString& name, const QString& words, const QString& tip, bool checkable = true);
    void change(const std::function<void(MapCanvas::Options&)>& how);
    void showOptions();
    void refreshHome();
    void load();
    void take(const LogPlaces& places, const QString& problem);
    void readChosen();
    void openPlaces(const QStringList& places, const QPoint& globalAt);
    void choose(const QUuid& uid);
    void listContacts(const QVector<LogContact>& contacts, qint64 total, const QPoint& globalAt);
    void placeSpots();
    void goTo(int spot);
    void togglePlay();
    void playStep();
    void stopPlay();
    void showNote();

    const QPointer<LogbookAccess> m_logbook;
    const std::function<QDateTime()> m_now;
    LogFilter m_filter;
    MapCanvas::Options m_options; // As the operator set them, also without a grid square.
    bool m_hasHome{false};

    Strip* m_strip;
    MapCanvas* m_canvas;
    QLabel* m_note;
    QPushButton* m_world;
    QPushButton* m_beam;
    QPushButton* m_paths;
    QPushButton* m_grids;
    QPushButton* m_night;
    QPushButton* m_spots;
    QPushButton* m_colours;
    QPushButton* m_play;

    LogPlaces m_places;
    QString m_problem;
    bool m_known{false}; // Whether m_places is the answer for m_filter.
    QPointer<LogbookWorker> m_asked;
    int m_question{0}; // Counts showContacts(), so that a late answer is not used.
    bool m_again{false};
    QVector<QUuid> m_chosen;
    int m_choice{0};

    bool m_reveal{false}; // Once what is chosen has been read.

    QPointer<LiveSpots> m_live;
    GoToSpot m_go;
    QString m_refused; // Why the last click on a spot did nothing.
    QHash<QString, std::optional<GeoPosition>> m_spotPlaces; // By callsign.

    QTimer m_loadTimer{this}, m_nightTimer{this}, m_playTimer{this};
    int m_month{0}, m_monthStep{1};
};

} // namespace NereusSDR
