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
// The name an operator knows a detail by, from its ADIF name.
QString fieldInWords(const QString& adifName);
// "Under 500 mi", "500 to 1,000 mi", "10,000 mi and more".
QString distanceInWords(const LogDistance& distance);

// Makes one change to any number of contacts, 64 at a time, as one group that
// one Undo takes back. It ends where the log refuses, and says how far it came.
class NEREUS_GUI_EXPORT LogChanger final : public QObject {
    Q_OBJECT
public:
    struct Job {
        QString title;
        LogSource source{LogSource::Operator};
        // Either these, in this order,
        QVector<ContactChange> changes;
        // or the same for each of these contacts.
        QVector<QUuid> contacts;
        LogAction action{LogAction::Edit};
        QMap<QString, QString> fields;
    };
    struct Outcome {
        QUuid group;  // For Undo. Null when nothing was changed.
        int done{0};  // Contacts.
        int asked{0};
        QString problem; // Why not all were, for the operator.
    };

    LogChanger(LogbookAccess* logbook, QObject* parent);
    bool isBusy() const { return m_busy; }
    void run(Job job, std::function<void(Outcome)> done);
    // After the 64 that are being saved.
    void stop() { m_stop = true; }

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
    void step();
    void apply(QVector<ContactChange> changes);
    void finish(const QString& problem);

    const QPointer<LogbookAccess> m_logbook;
    bool m_busy{false};
    bool m_stop{false};
    Job m_job;
    Outcome m_outcome;
    qsizetype m_next{0};
    std::function<void(Outcome)> m_done;
};

} // namespace NereusSDR
