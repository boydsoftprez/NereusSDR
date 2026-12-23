// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook window.
#pragma once

#include "core/logbook/LogTypes.h"
#include "core/wavelog/WavelogSync.h"
#include "gui/NereusGuiExport.h"

#include <QHash>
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

namespace NereusSDR {

class LogMenus;
class LogbookAccess;
class LogbookLinks;
class LogbookWorker;
class PanelArea;
class SentPanels;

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
    // Where the station logs from. Empty shows a dash.
    void setLocation(const QString& words);

    // Shows this across the top in every layout, for as long as it is visible.
    void addStrip(QWidget* strip);

    // Lets panels go to the main window, which shows those in `sent`.
    void setSentPanels(SentPanels* sent);
    // To the layout it left, which is shown.
    void bringBack(const QString& id);

signals:
    // The operator wants to put this service right: "wavelog" or "qrz".
    void fixRequested(const QString& service);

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
    QWidget* makeTrouble();
    QWidget* makeButtons();
    Total makeTotal(QHBoxLayout* row, const QString& name, const QString& title, int goal);
    void fillPanelsMenu();
    void saveArrangement();
    void restoreGeometryOrDefault();
    void showRadio();
    void readTotals();
    void showTotals(const std::optional<LogTotals>& totals);
    void askQrz();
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
    Service m_qrz;

    QLabel* m_frequency;
    QLabel* m_band;
    QLabel* m_mode;
    QLabel* m_slice;
    QLabel* m_clock;
    QLabel* m_location;
    QLabel* m_contacts;
    Mark* m_here;
    Mark* m_core;
    Mark* m_wavelog;
    Mark* m_qrzMark;
    Total m_countries;
    Total m_states;
    Total m_zones;

    QWidget* m_trouble;
    QLabel* m_troubleWords;
    QPushButton* m_fix;
    QString m_troubleOf;             // The service in the strip.
    QHash<QString, QString> m_later; // The trouble the operator has put off, by service.
};

} // namespace NereusSDR
