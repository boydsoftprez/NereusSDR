// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original Station locations panel of the station logbook.
#pragma once
#include "gui/logbook/LogbookPanel.h"

#include <QDialog>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QPointer>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QVBoxLayout;

namespace NereusSDR {

class LogbookAccess;
class LogChanger;
class ServiceStates;
class StationPlaces;
class UndoBar;

// One station location, to enter or to change.
class NEREUS_GUI_EXPORT LocationEditor final : public QDialog {
    Q_OBJECT
public:
    // Without an id it is a new one. `cannotRemove` is why it has to stay.
    LocationEditor(StationPlaces* places, const QJsonObject& place, const QString& cannotRemove, QWidget* parent);
    // Wavelog's own locations to choose from, and which one this is now. While
    // `problem` has words nothing can be chosen, and they say why.
    void setWavelog(const QJsonArray& stations, const QJsonValue& now, const QString& problem);
    // Not while it is being saved: what was chosen for Wavelog follows then.
    void reject() override;

signals:
    // Saved, with what was chosen for Wavelog when that was changed: a number,
    // "doNotSend", or null for none.
    void saved(const QJsonObject& place, bool wavelogChanged, const QJsonValue& wavelog);
    void removed(const QString& name);

private:
    void save();
    void say(const QString& field, const QString& words);

    const QPointer<StationPlaces> m_places;
    QJsonObject m_place;
    QHash<QString, QLineEdit*> m_edits; // By their name in a location.
    QHash<QString, QLabel*> m_problems;
    QComboBox* m_wavelog;
    QLabel* m_wavelogWords;
    QLabel* m_message;
    QPushButton* m_save;
    QPushButton* m_cancel;
    QPushButton* m_remove;
    bool m_saving{false};
};

// The places the station logs from: the one in use, how many contacts were made
// at each, and what each is in Wavelog.
class NEREUS_GUI_EXPORT LocationsPanel final : public LogbookPanel {
    Q_OBJECT
public:
    LocationsPanel(LogbookAccess* logbook, StationPlaces* places, QWidget* parent);
    QString id() const override { return QStringLiteral("locations"); }
    QString title() const override;
    QSize usableMinimum() const override { return {300, 180}; }
    void showChosen(const QVector<QUuid>& contacts) override;

protected:
    void showEvent(QShowEvent* event) override;

private:
    void refresh();
    void askWavelog();
    QWidget* makeCard(const QJsonObject& place);
    void edit(const QJsonObject& place);
    void moveHere(const QJsonObject& place);
    QString wavelogProblem() const;

    const QPointer<LogbookAccess> m_logbook;
    const QPointer<StationPlaces> m_places;
    LogChanger* m_changer;
    ServiceStates* m_services;
    QVBoxLayout* m_cards;
    QLabel* m_empty;
    QLabel* m_problem;
    QPushButton* m_add;
    UndoBar* m_said;
    QVector<QUuid> m_chosen;
    QJsonArray m_stations;            // Wavelog's.
    QHash<QString, QJsonValue> m_map; // What each place is there, by its id.
    QString m_wavelogProblem;
    bool m_wavelogKnown{false};
    bool m_wavelogAsked{false};
};

} // namespace NereusSDR
