// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original logging of contacts that WSJT-X finished.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/LogTypes.h"
#include "core/logbook/ServiceQueue.h"

#include <QList>
#include <QMap>
#include <QObject>
#include <QPointer>
#include <QTimer>

#include <functional>
#include <utility>

namespace NereusSDR {

class LogbookAccess;
class WsjtxClient;
struct WsjtxLogged;

struct WsjtxTimes {
    int silentMs{60 * 1000}; // WSJT-X says something every 15 seconds.
    int pairMs{1000};        // How long a contact waits for its other message.
};

// Puts the contacts that WSJT-X finishes in the station log. One goes in by
// itself when the operator has turned that on. Otherwise, and when the station
// was logged on that band in that kind of mode within 10 minutes, it is held
// until the operator logs or skips it. It never touches the contact being
// typed. Lives on the main thread; the log is read on its own.
//
// For the WSJT-X page of Setup: show statusText(), helpText() and notice(), bind
// isAutomatic() and isListening() to two switches with setAutomatic() and
// setListening(), and read them all again on changed(). The address and port
// are the settings WsjtxAddress and WsjtxPort, read by setListening(true).
class NEREUS_CORE_EXPORT WsjtxLogging final : public QObject {
    Q_OBJECT
public:
    enum class Hearing { Off, NotHeardYet, Heard, Silent };
    struct Held {
        QUuid uid;
        LogEntry entry;
        QString why; // For the operator.
    };
    struct Logged {
        LogEntry entry;
        QString country; // Empty when the callsign does not tell.
        QString first;   // What it was the first of, as LogFilter::first names it.
    };
    static constexpr int kMostHeld = 200;
    static constexpr int kSameMinutes = 10;

    // `logbook` finds the log when it is needed, as a window can change it.
    WsjtxLogging(WsjtxClient* client, std::function<LogbookAccess*()> logbook, const QString& heldPath,
                 QObject* parent = nullptr, const WsjtxTimes& times = {});
    ~WsjtxLogging() override; // What is not in the log yet is held.

    // Where the operator logs from now, by ADIF name, for what WSJT-X does not say.
    void setPlace(std::function<QMap<QString, QString>()> place) { m_place = std::move(place); }
    // Adds to a contact, as it comes in, what is so of every contact made here
    // now: the park or summit that the operator is at.
    using Portable = std::function<void(QMap<QString, QString>& fields)>;
    void setPortable(Portable portable) { m_portable = std::move(portable); }

    // Beside the settings. Contacts are not settings, which go into support
    // bundles.
    static QString heldPath();
    // The same for one contact in every window and program that hears of it.
    static QUuid identityOf(const LogEntry& entry);

    bool isAutomatic() const; // Off until the operator turns it on.
    void setAutomatic(bool on);
    bool isListening() const;
    void setListening(bool on); // Also the next time NereusSDR starts.

    Hearing hearing() const { return m_hearing; }
    // NotHeard once WSJT-X was heard and went silent. Never heard is no problem.
    ServiceProblem problem() const;
    QString statusText() const;
    QString helpText() const; // What to set in WSJT-X. Empty while it is heard.
    QString notice() const;   // What is wrong with the waiting list itself.

    const QList<Held>& held() const { return m_held; } // Newest first.
    bool isSaving(const QUuid& uid) const { return m_saving.contains(uid); }
    void logHeld(const QUuid& uid);
    void skip(const QUuid& uid);
    void readHeld(); // Again, as another window may have changed it.
    // What went into the log since this was made, newest first.
    const QList<Logged>& logged() const { return m_logged; }

signals:
    void changed();

private:
    struct Coming {
        QUuid uid;
        LogEntry entry;
        bool rested{false}; // Its other message had its time.
        bool saving{false};
    };
    void take(const WsjtxLogged& contact);
    void next();
    void decide(const Coming& contact);
    void finish(const QUuid& uid);
    void save(const QUuid& uid, const LogEntry& entry, std::function<void(QString problem)> done);
    void addLogged(const Logged& contact);
    void hold(const QUuid& uid, const LogEntry& entry, const QString& why);
    void changeHeld(const std::function<void(QList<Held>&)>& change);
    bool saveHeld();
    bool writeChanges();
    void setHearing(Hearing hearing);

    const QPointer<WsjtxClient> m_client;
    const std::function<LogbookAccess*()> m_logbook;
    std::function<QMap<QString, QString>()> m_place;
    Portable m_portable;
    const QString m_path;
    const WsjtxTimes m_times;
    QTimer m_silence;
    Hearing m_hearing{Hearing::Off};
    bool m_couldNotListen{false};
    QList<Coming> m_coming;
    bool m_deciding{false};
    QList<QUuid> m_done; // The latest ones, whatever became of them.
    QList<QUuid> m_saving;
    QList<Held> m_held;
    QList<std::function<void(QList<Held>&)>> m_unsaved; // Changes that the file does not have.
    QTimer m_saveAgain;
    bool m_unwritten{false}; // They could not be written.
    QList<Logged> m_logged;
};

} // namespace NereusSDR
