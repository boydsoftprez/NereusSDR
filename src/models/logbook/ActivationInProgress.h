// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original parks and summits.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/ActivationFiles.h"
#include "core/logbook/Activations.h"

#include <QDateTime>
#include <QMap>
#include <QObject>
#include <QPointer>
#include <QTimer>

#include <functional>
#include <optional>

namespace NereusSDR {

class ContactInProgress;
class LogbookAccess;
class LogbookWorker;

// The park and the summit this computer is operating from, one of each at a
// time. While one runs, every contact logged here has its reference and its
// grid, or no grid of this station when none was entered. It never touches the radio.
class NEREUS_CORE_EXPORT ActivationInProgress : public QObject {
    Q_OBJECT
public:
    using Program = Activation::Program;
    using Done = std::function<void(QString problem)>; // Empty when it was done.
    // How long before the UTC day ends the operator is told.
    static constexpr int kWarnMinutes = 60;
    static constexpr int kTickMs = 15 * 1000;

    ActivationInProgress(ContactInProgress* contact, std::function<QDateTime()> now);
    void setLogbook(LogbookAccess* logbook); // Not owned.

    // The newest one, also when it is finished. Not known before the first.
    const Activation& activation(Program program) const { return state(program).activation; }
    bool isRunning(Program program) const { return activation(program).isRunning(); }
    // Why none can be started or finished now. Empty when it can.
    QString unavailableReason() const;
    void start(Program program, const QString& typedReference, const QString& typedGrid, Done done = {});
    void finish(Program program, Done done = {});

    const ActivationProgress& progress(Program program) const { return state(program).progress; }
    const HuntedPlaces& hunted(Program program) const { return state(program).hunted; }
    bool isCounted() const { return m_counted; } // The two above are of this log.
    QDate today() const { return m_now().toUTC().date(); }
    // Until 00:00 UTC, rounded up.
    int minutesLeftToday() const;

    // What contacts made now are logged with, by ADIF name.
    QMap<QString, QString> fields() const;
    // Puts them in a contact that has the station's place already, and the operator's callsign where it has none.
    void addTo(QMap<QString, QString>& contact) const;
    // The operator's own callsign as it is in the settings.
    static QString ownCall();
    // The files to upload. For the program itself, or with `chaser` those of
    // the contacts with summits that were made from anywhere else.
    void makeFiles(Program program, bool chaser, std::function<void(ActivationFiles)> done);

signals:
    void changed();

private:
    struct State {
        Activation activation;
        ActivationProgress progress;
        HuntedPlaces hunted;
    };
    const State& state(Program program) const { return program == Program::Pota ? m_pota : m_sota; }
    void follow();
    void read();
    void tick();
    void save(const Activation& activation, Done done);

    const std::function<QDateTime()> m_now;
    QPointer<LogbookAccess> m_logbook;
    QPointer<LogbookWorker> m_log;
    QTimer m_timer;
    QDate m_day; // Of the last count.
    State m_pota, m_sota;
    bool m_counted{false};
    bool m_reading{false};
    bool m_readAgain{false};
    quint32 m_saves{0}; // Activations started or finished here.
};

} // namespace NereusSDR
