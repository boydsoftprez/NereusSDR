// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#pragma once
#include "SpotLook.h"
#include "core/logbook/ActivationFiles.h"
#include "core/logbook/Activations.h"
#include "gui/NereusGuiExport.h"
#include "gui/logbook/LogbookPanel.h"

#include <QHash>
#include <QVector>

#include <functional>

class QGridLayout;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QPushButton;
class QVBoxLayout;

namespace NereusSDR {

class ActivationInProgress;
class ContactInProgress;
class LiveSpots;

// Operating from a park or a summit, and working those who do: how far the
// activation is, its files, the spots, and what was hunted.
//
// Settings: Logbook/Parks/Show ("POTA" or "SOTA") and Logbook/Parks/Folder.
class NEREUS_GUI_EXPORT ParksPanel final : public LogbookPanel {
    Q_OBJECT
public:
    using Program = Activation::Program;
    ParksPanel(LiveSpots* spots, ContactInProgress* contact, GoToSpot go, QWidget* parent);
    QString id() const override { return QStringLiteral("parks"); }
    QString title() const override;
    QSize usableMinimum() const override { return {290, 200}; }

    // Opens the dialog that sends a spot. It sends nothing by itself.
    void setSpotting(std::function<void(const QString& call, const QString& reference)> spot);
    // In place of the system's dialogs. `folder` returns nothing when the
    // operator changed his mind.
    void setAsking(std::function<QString()> folder, std::function<bool(const QString& name)> mayReplace);

signals:
    // To show in the Log panel.
    void contactsWanted(const NereusSDR::LogFilter& filter);

protected:
    void showEvent(QShowEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    class SpotRow;
    QWidget* makeStart();
    QWidget* makeRunning();
    QLineEdit* makeField(const QString& name, const QString& title, QWidget* parent);
    void showProgram(Program program);
    void refresh();
    void showActivation();
    void showTheirs();
    void showSpots();
    void showHunted();
    void placeChips();
    void activate();
    void exportFiles(bool chaser);
    void save(const ActivationFiles& files);
    void say(const QString& words, bool good);

    LiveSpots* const m_spots;
    ContactInProgress* const m_contact;
    ActivationInProgress* const m_activation;
    const GoToSpot m_go;
    std::function<void(const QString&, const QString&)> m_spot;
    std::function<QString()> m_askFolder;
    std::function<bool(const QString&)> m_mayReplace;
    Program m_program{Program::Pota};

    QPushButton* m_parks;
    QPushButton* m_summits;
    QHash<QString, QLabel*> m_figures; // By object name.
    QLabel* m_said;
    QWidget* m_start;
    QLineEdit* m_reference;
    QLineEdit* m_grid;
    QPushButton* m_activate;
    QLabel* m_last;
    QPushButton* m_exportLast;
    QWidget* m_running;
    QLabel* m_where;
    QLabel* m_named;
    QLabel* m_count;
    QLabel* m_words;
    QLabel* m_warning;
    QLabel* m_since;
    QLabel* m_reasons;
    QHBoxLayout* m_buttons;
    QHBoxLayout* m_moreButtons; // For what does not fit beside Spot myself.
    QPushButton* m_self;
    QPushButton* m_export;
    QPushButton* m_finish;
    QLabel* m_theirsTitle;
    QLineEdit* m_theirs;
    QLabel* m_theirsWords;
    QLabel* m_onAir;
    QVBoxLayout* m_rows;
    QLabel* m_onAirWords;
    QVector<RankedSpot> m_shown;
    QMap<QString, int> m_shownHunted;
    QLabel* m_most;
    QGridLayout* m_chips;
    QVector<QPushButton*> m_chipButtons;
    QStringList m_chipWords;
    int m_chipColumns{0};
    QLabel* m_mostWords;
    QPushButton* m_chaser;
    QLabel* m_chaserWords;
    bool m_busy{false};
};

} // namespace NereusSDR
