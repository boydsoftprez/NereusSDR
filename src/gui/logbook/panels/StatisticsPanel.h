// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original Statistics panel of the station logbook.
#pragma once

#include "core/logbook/LogStatistics.h"
#include "gui/NereusGuiExport.h"
#include "gui/logbook/LogbookPanel.h"

#include <QPointer>
#include <QTimer>

#include <memory>

class QComboBox;
class QLabel;
class QPushButton;
class QScrollArea;

namespace NereusSDR {

class LogbookAccess;

// Figures and charts of the contacts that the Log panel's filters find: hours,
// bands, days, years, modes, countries and distances. Each one opens its
// contacts in the Log panel. The log counts on its own thread, and nothing here
// runs while the panel is hidden.
class NEREUS_GUI_EXPORT StatisticsPanel final : public LogbookPanel {
    Q_OBJECT
public:
    explicit StatisticsPanel(LogbookAccess* logbook, QWidget* parent = nullptr);
    ~StatisticsPanel() override;

    QString id() const override { return QStringLiteral("stats"); }
    QString title() const override;
    QSize usableMinimum() const override { return {300, 200}; }

    void showContacts(const LogFilter& filter) override;
    // What is on screen.
    const StatisticsResult& result() const { return m_result; }

protected:
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    class Chart;
    class Hours;
    class Calendar;
    class Bars;
    class Figure;
    class Tile;
    struct Count;

    void load();
    void take(const StatisticsResult& result);
    void showDays();
    void showCountries();
    void showWholeLog();
    void arrange();

    const QPointer<LogbookAccess> m_logbook;
    LogFilter m_filter;
    StatisticsResult m_result;
    std::shared_ptr<Count> m_counting;
    bool m_again{false}; // The log changed while it was being counted.
    QTimer m_changedTimer{this};
    QString m_year; // On the calendar. As it was chosen, or the last one.
    bool m_allCountries{false};

    QWidget* m_strip;
    QLabel* m_stripWords;
    QLabel* m_empty;
    QScrollArea* m_scroll;
    QWidget* m_board;
    QWidget* m_figures;
    QLabel* m_countsWords;
    QComboBox* m_years;
    QPushButton* m_moreCountries;
    Hours* m_hours;
    Calendar* m_calendar;
    Bars* m_bands;
    Bars* m_byYear;
    Bars* m_modes;
    Bars* m_countries;
    Bars* m_distances;
    Bars* m_farthest;
    Tile* m_figuresTile;
    Tile* m_hoursTile;
    Tile* m_bandsTile;
    Tile* m_calendarTile;
    Tile* m_yearsTile;
    Tile* m_modesTile;
    Tile* m_countriesTile;
    Tile* m_distancesTile;
    Tile* m_farthestTile;
};

} // namespace NereusSDR
