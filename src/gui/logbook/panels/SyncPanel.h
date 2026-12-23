// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original Sync and history panel of the station logbook.
#pragma once
#include "QuestionView.h"
#include "gui/logbook/LogbookPanel.h"

#include <QPointer>
#include <QTimer>

#include <functional>

class QGridLayout;
class QLabel;
class QPushButton;
class QVBoxLayout;

namespace NereusSDR {

class ContactActions;
class LogbookAccess;
class ServiceStates;
class UndoBar;

// How the log and the logging services stand to each other: each service with
// what waits, the questions for the operator, and everything that was done to
// the log, which can be undone from here.
class NEREUS_GUI_EXPORT SyncPanel final : public LogbookPanel {
    Q_OBJECT
public:
    static constexpr int kPage = 50;

    SyncPanel(LogbookAccess* logbook, QWidget* parent, std::function<QDateTime()> now = {});
    QString id() const override { return QStringLiteral("sync"); }
    QString title() const override;
    QSize usableMinimum() const override { return {320, 200}; }

signals:
    // The operator wants to put this service right, or to set it up.
    void fixRequested(const QString& service);
    // Wavelog and this log are to be compared from the start: Setup's first look.
    void compareWanted();

protected:
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    class Tile;
    struct Group {
        LogGroup group;
        bool reachesWavelog{false};
        bool operator==(const Group& other) const;
    };
    void refreshTiles();
    void showRefused();
    void askService(Tile* tile, const QString& what, const QString& busy, const QJsonObject& more = {});
    void read();
    void showHistory();
    QWidget* makeRow(const Group& group);
    QString madeOn(const LogGroup& group) const;

    const QPointer<LogbookAccess> m_logbook;
    const std::function<QDateTime()> m_now;
    ServiceStates* m_services;
    ContactActions* m_actions;
    QTimer m_settle;
    QVector<Tile*> m_tiles;
    QWidget* m_refusedBox;
    QLabel* m_refusedWords;
    QVector<QUuid> m_refused;
    QuestionView* m_questions;
    int m_open{0};
    QVBoxLayout* m_rows;
    QWidget* m_head;
    QLabel* m_empty;
    QPushButton* m_older;
    UndoBar* m_said;
    QVector<Group> m_groups;
    int m_wanted{kPage};
    bool m_more{false};
    bool m_narrow{false};
    bool m_shown{false};
};

} // namespace NereusSDR
