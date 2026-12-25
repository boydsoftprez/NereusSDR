// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original problem strip of the station logbook.
#pragma once
#include "gui/NereusGuiExport.h"

#include <QDateTime>
#include <QString>
#include <QTimer>
#include <QVector>
#include <QWidget>

#include <functional>

class QLabel;
class QPushButton;

namespace NereusSDR {

class LogbookAccess;
class ServiceStates;

struct LogbookProblem {
    QString service; // As serviceName() has it, "log", "core" or "backup".
    QString words;   // For the operator, with what waits.
    bool severe{true}; // It does not come right by itself.
    bool operator==(const LogbookProblem&) const = default;
};

// What is wrong now, the most serious first. `local` is what runs on this
// computer and not on the Core.
NEREUS_GUI_EXPORT QVector<LogbookProblem> logbookProblems(const LogbookAccess* logbook, const ServiceStates& services,
                                                         const QVector<LogbookProblem>& local = {});

// The strip over the logbook when something is wrong. It shows the most serious
// problem and how many more there are. Later puts away what is wrong now until
// midnight on this computer's clock. The dots in the status trail stay as they
// are.
//
// Setting: Logbook/Later, the day and what was put away on it.
class NEREUS_GUI_EXPORT ProblemStrip final : public QWidget {
    Q_OBJECT
public:
    // `now` gives local time.
    explicit ProblemStrip(QWidget* parent, std::function<QDateTime()> now = {});
    void setProblems(const QVector<LogbookProblem>& problems);
    // The one that is shown. Empty for none.
    QString service() const { return m_service; }

signals:
    void fixRequested(const QString& service);

private:
    void refresh();
    void later();

    const std::function<QDateTime()> m_now;
    QVector<LogbookProblem> m_problems;
    QString m_service;
    QTimer m_midnight;
    QLabel* m_title;
    QLabel* m_words;
    QLabel* m_more;
};

} // namespace NereusSDR
