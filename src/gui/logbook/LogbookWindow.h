// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook window.
#pragma once

#include "ProblemStrip.h"
#include "core/logbook/LogTypes.h"
#include "core/wavelog/WavelogSync.h"
#include "gui/NereusGuiExport.h"

#include <QHash>
#include <QMap>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QWidget>

#include <functional>
#include <optional>

class QAbstractButton;
class QHBoxLayout;
class QLabel;
class QMenu;
class QPushButton;
class QVBoxLayout;

namespace NereusSDR {

class ContactInProgress;
class FlowLayout;
class LogMenus;
class LogbookAccess;
class LogbookLinks;
class LogbookWorker;
class PanelArea;
class SentPanels;
class ServiceStates;
class StationPlaces;

// The logbook in a window of its own: the radio, the state of the log and its
// services, and what is confirmed along the top, and panels in ten layouts
// below. The log is only ever read on its own thread.
//
// Settings: Logbook/Layout, Logbook/Layouts/<name> once the operator has
// changed that layout, and Logbook/WindowGeometry.
class NEREUS_GUI_EXPORT LogbookWindow final : public QWidget {
    Q_OBJECT
public:
    // The radio is read this often and no oftener, and only while the window
    // is on screen.
    static constexpr int kRadioMs = 100;

    // `radio` says what the radio is on, and nothing when there is none.
    // `now` gives the time for the clock. `links` is for panels that are in
    // more than this window. Without it the window has its own.
    LogbookWindow(LogbookAccess* logbook, WavelogSync::Reader radio, QWidget* parent = nullptr,
                  std::function<QDateTime()> now = {}, LogbookLinks* links = nullptr);
    ~LogbookWindow() override;

    PanelArea* panels() const { return m_panels; }
    void showLayout(const QString& name);
    QString layoutName() const { return m_layout; }
    void resetLayout(); // The one that is shown.
    // Opens the Log panel with these contacts, for a panel that opens some.
    void showInLog(const LogFilter& filter);
    LogbookLinks* links() const { return m_links; }
    LogMenus* logMenus() const { return m_logMenus; }
    // The station locations to choose from.
    void setPlaces(StationPlaces* places);
    // Says what goes on every contact now, with a way to finish it.
    void setContact(ContactInProgress* contact);
    // Where the station logs from. Empty shows a dash.
    void setLocation(const QString& words);
    // Something on this computer that the Core does not know of. Without words
    // it is right again.
    void setLocalProblem(const LogbookProblem& problem);

    // Shows this across the top in every layout, for as long as it is visible.
    void addStrip(QWidget* strip);

    // Lets panels go to the main window, which shows those in `sent`.
    void setSentPanels(SentPanels* sent);
    // To the layout it left, which is shown.
    void bringBack(const QString& id);

signals:
    // The operator wants to put this right: a service as serviceName() has it,
    // or "core".
    void fixRequested(const QString& service);
    void setupWanted();
    // This one is in the main window, which is to bring it to the front.
    void sentPanelWanted(const QString& id);

protected:
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void moveEvent(QMoveEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    class Words;
    class Mark;
    class Dial;
    struct Service {
        QString state; // "ok", "off", "waiting", "broken" or empty for not known.
        QString problem;
        int waiting{0};
    };
    struct Total {
        QLabel* number;
        QLabel* goal;
        Dial* dial;
    };

    QWidget* makeHeader();
    QWidget* makeButtons();
    Total makeTotal(QHBoxLayout* row, const QString& name, const QString& title, int goal);
    void fillPanelsMenu();
    void saveArrangement();
    void restoreGeometryOrDefault();
    void showRadio();
    void readTotals();
    void showTotals(const std::optional<LogTotals>& totals);
    void fix(const QString& service);
    void showPanel(const QString& id); // Wherever it is.
    void showPlace();
    void fitPlace();
    void fitMode();
    void fillPlaces();
    void showTrail();

    const QPointer<LogbookAccess> m_logbook;
    const WavelogSync::Reader m_radio;
    const std::function<QDateTime()> m_now;
    QString m_layout;
    PanelArea* m_panels{nullptr};
    LogbookLinks* const m_links;
    QPointer<SentPanels> m_sent;
    QMenu* m_panelsMenu{nullptr};
    LogMenus* m_logMenus{nullptr};
    QHash<QString, QAbstractButton*> m_layoutButtons;

    QTimer m_radioTimer;
    QTimer m_totalsTimer;
    QTimer m_geometryTimer;
    QPointer<LogbookWorker> m_asked; // While it counts.
    bool m_countAgain{false};
    ServiceStates* m_services{nullptr};
    QMap<QString, LogbookProblem> m_local;
    QPointer<StationPlaces> m_places;

    QLabel* m_frequency;
    QLabel* m_band;
    QLabel* m_mode;
    QVBoxLayout* m_radioColumn; // The frequency, and what is below it.
    QHBoxLayout* m_radioLine;
    QLabel* m_slice;
    QLabel* m_clock;
    QPushButton* m_location;
    FlowLayout* m_buttons;
    QString m_place; // What it says, in full.
    QMenu* m_placesMenu;
    QLabel* m_contacts;
    Mark* m_here;
    Mark* m_core;
    Mark* m_wavelog;
    Mark* m_qrzMark;
    Total m_countries;
    Total m_states;
    Total m_zones;

    ProblemStrip* m_trouble;
};

} // namespace NereusSDR
