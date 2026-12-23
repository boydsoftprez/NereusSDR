// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original questions of the station logbook.
#pragma once
#include "core/logbook/LogTypes.h"
#include "gui/NereusGuiExport.h"

#include <QHash>
#include <QPointer>
#include <QWidget>

class QLabel;
class QVBoxLayout;

namespace NereusSDR {

class LogbookAccess;

// The questions about the log that only the operator can answer, each with what
// it is about and its answers. One that was answered anywhere goes away when
// the log says so. Nothing is done before a press.
class NEREUS_GUI_EXPORT QuestionView final : public QWidget {
    Q_OBJECT
public:
    static constexpr int kMostShown = 20;

    struct Item {
        LogQuestion question;
        QVector<LogContact> contacts; // The first two it is about.
    };

    QuestionView(LogbookAccess* logbook, QWidget* parent);
    // The oldest ones, and how many there are in all.
    void setQuestions(const QVector<Item>& items, int all);
    // How the Core says Wavelog is: ServiceStates::of("wavelog").
    void setWavelog(const QJsonObject& state);

signals:
    void contactsWanted(const NereusSDR::LogFilter& filter);
    // An answer was taken, with something to say about it or not.
    void answered(const QString& words);
    // Both logs are to be compared from the start, which begins with counts.
    void compareWanted();

private:
    class Card;
    QString blocked(const LogQuestion& question) const;
    void refresh();
    void send(const QUuid& question, QJsonObject answer);

    const QPointer<LogbookAccess> m_logbook;
    QJsonObject m_wavelog;
    QVBoxLayout* m_column;
    QLabel* m_title;
    QLabel* m_more;
    QHash<QUuid, Card*> m_cards;
};

} // namespace NereusSDR
