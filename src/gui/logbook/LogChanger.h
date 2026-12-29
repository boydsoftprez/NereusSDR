// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original changes to many logged contacts.
#pragma once

#include "core/logbook/LogTypes.h"
#include "gui/NereusGuiExport.h"

#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QUuid>
#include <QVector>

#include <functional>
#include <optional>

namespace NereusSDR {

class LogbookAccess;

// "1 contact" or "1,234 contacts".
QString contactsInWords(qint64 count);
// "Wavelog, QRZ and eQSL"
QString servicesInWords(const QStringList& names);
// "1 contact is" or "1,234 contacts are".
QString contactsAreInWords(qint64 count);
// "1,234 contacts" when that was all of them, and otherwise "640 of 1,234 contacts".
QString partInWords(qint64 done, qint64 asked);
// The name an operator knows a detail by, from its ADIF name.
QString fieldInWords(const QString& adifName);
// "Under 500 mi", "500 to 1,000 mi", "10,000 mi and more".
QString distanceInWords(const LogDistance& distance);

// Makes one change to any number of contacts, 64 at a time, as one group that
// one Undo takes back. It ends where the log refuses, and says how far it came.
// The change itself is LogWork's, so it goes on when this is gone.
class NEREUS_GUI_EXPORT LogChanger final : public QObject {
    Q_OBJECT
public:
    struct Outcome {
        QUuid group;  // For Undo. Null when nothing was changed.
        int done{0};  // Contacts.
        int asked{0};
        QString problem; // Why not all were, for the operator.
        QString words;   // All of it, as the job says it.
    };
    struct Job {
        QString title;
        LogSource source{LogSource::Operator};
        // Either these, in this order,
        QVector<ContactChange> changes;
        // or the same for each of these contacts.
        QVector<QUuid> contacts;
        LogAction action{LogAction::Edit};
        QMap<QString, QString> fields;
        // What came of it, for the operator. It is asked when whoever started
        // this may be gone, so it uses nothing of theirs.
        std::function<QString(const Outcome&)> said;
    };

    LogChanger(LogbookAccess* logbook, QObject* parent);
    bool isBusy() const { return m_busy; }
    void run(Job job, std::function<void(Outcome)> done);
    // After the 64 that are being saved.
    void stop();

    // Which services that would be, as the operator calls them. Nothing from a
    // Core that cannot say.
    static void askServices(LogbookAccess* logbook, QObject* context, std::function<void(std::optional<QStringList>)> done);

    // Asks the Core to send these to the logging services, and answers with
    // what became of them, in words.
    static void sendToServices(LogbookAccess* logbook, QObject* context, const QVector<QUuid>& contacts,
                               std::function<void(bool ok, QString words)> done);

signals:
    void progressed(int done, int asked);

private:
    friend class LogWork;
    void finished(const Outcome& outcome);
    bool isSeen() const; // By the operator.

    const QPointer<LogbookAccess> m_logbook;
    bool m_busy{false};
    std::function<void(Outcome)> m_done;
};

// The change to many contacts that is being made in a log, one at a time, and
// what came of the last one while nobody has been told. It belongs to the log
// and not to a panel, so it goes on when the window that asked for it is closed.
class NEREUS_GUI_EXPORT LogWork final : public QObject {
    Q_OBJECT
public:
    struct Untold {
        QString words; // Empty when there is nothing to tell.
        QUuid group;   // For Undo. Null when there is none.
    };
    // The one of this log. Null without a log.
    static LogWork* of(LogbookAccess* logbook);

    bool isBusy() const { return m_busy; }
    int done() const { return m_outcome.done; }
    int asked() const { return m_outcome.asked; }
    bool isStopping() const { return m_busy && m_stop; }
    void stop(); // After the 64 that are being saved.

    const Untold& untold() const { return m_untold; }
    void setTold();
    void undo(); // What is untold, which then says what came of that.

signals:
    void changed();

private:
    friend class LogChanger;
    explicit LogWork(LogbookAccess* logbook);
    void start(LogChanger::Job job, LogChanger* from);
    void step();
    void apply(QVector<ContactChange> changes);
    void finish(const QString& problem);

    LogbookAccess* const m_logbook; // Its parent.
    QPointer<LogChanger> m_from;
    LogChanger::Job m_job;
    LogChanger::Outcome m_outcome;
    Untold m_untold;
    qsizetype m_next{0};
    bool m_busy{false};
    bool m_stop{false};
};

} // namespace NereusSDR
