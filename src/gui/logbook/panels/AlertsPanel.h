// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#pragma once
#include "SpotLook.h"
#include "gui/NereusGuiExport.h"
#include "gui/logbook/LogbookPanel.h"

class QBoxLayout;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QVBoxLayout;

namespace NereusSDR {

class LiveSpots;

// What the operator wants to be told of when it is spotted.
class NEREUS_GUI_EXPORT AlertsPanel final : public LogbookPanel {
public:
    AlertsPanel(LiveSpots* spots, QWidget* parent);
    QString id() const override { return QStringLiteral("alerts"); }
    QString title() const override;
    QSize usableMinimum() const override { return {200, 150}; }

    // The alert that these choices make. Without an id, and with an empty name
    // when it cannot be one, for which `problem` says why.
    static AlertRule ruleFor(const QString& who, int need, const QString& band, const QString& mode, QString* problem);

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    void fitWidth();
    void showRules();
    void showCounts();
    void showAdd();
    void add();
    AlertRule choice(QString* problem) const;

    LiveSpots* const m_spots;
    QVBoxLayout* m_column;
    QLabel* m_empty;
    QVector<QWidget*> m_rows; // One for each rule, in their order.
    QVector<QBoxLayout*> m_lines; // In each of those, and the choices for a new one.
    QBoxLayout* m_choices;
    QVector<QLabel*> m_counts;
    QLineEdit* m_who;
    QComboBox* m_need;
    QComboBox* m_band;
    QComboBox* m_mode;
    QPushButton* m_add;
    QLabel* m_status;
};

// Tells of new alerts across the top of the logbook window. Gone when it is
// dismissed, or nothing in it is on the air any more.
class NEREUS_GUI_EXPORT AlertStrip final : public QWidget {
public:
    AlertStrip(LiveSpots* spots, GoToSpot go, QWidget* parent);

private:
    void refresh();
    LiveSpots* const m_spots;
    const GoToSpot m_go;
    QLabel* m_words;
    QPushButton* m_tune;
    QString m_refused;
};

} // namespace NereusSDR
