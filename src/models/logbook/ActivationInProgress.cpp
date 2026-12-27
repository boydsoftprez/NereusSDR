// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original parks and summits.
#include "ActivationInProgress.h"

#include "ContactInProgress.h"
#include "core/AppSettings.h"
#include "core/GreatCircle.h"
#include "core/LogbookStore.h"
#include "core/logbook/ContactFields.h"
#include "core/logbook/LogbookWorker.h"
#include "models/logbook/LogbookAccess.h"

#include <QUuid>

#include <memory>

namespace NereusSDR {

ActivationInProgress::ActivationInProgress(ContactInProgress* contact, std::function<QDateTime()> now)
    : QObject(contact), m_now(std::move(now))
{
    m_timer.setInterval(kTickMs);
    connect(&m_timer, &QTimer::timeout, this, &ActivationInProgress::tick);
}

void ActivationInProgress::setLogbook(LogbookAccess* logbook)
{
    if (m_logbook) { disconnect(m_logbook, nullptr, this, nullptr); }
    m_logbook = logbook;
    if (logbook) {
        connect(logbook, &LogbookAccess::changed, this, &ActivationInProgress::read);
        connect(logbook, &LogbookAccess::stateChanged, this, &ActivationInProgress::follow);
    }
    follow();
}

void ActivationInProgress::follow()
{
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    if (log != m_log || !log) { // Another log, with activations of its own.
        m_log = log;
        m_pota = {};
        m_sota = {};
        m_counted = false;
        m_reading = false;
        m_timer.stop();
        emit changed();
    }
    read();
}

// One reading at a time, and one after it for what changed meanwhile.
void ActivationInProgress::read()
{
    if (!m_log) { return; }
    if (m_reading) {
        m_readAgain = true;
        return;
    }
    m_reading = true;
    m_readAgain = false;
    // A long activation is read in parts, so that a contact can be logged
    // between them.
    struct Part {
        State state;
        ActivationBook::Place after;
        QVector<LogContact> contacts;
        QString problem;
    };
    struct Work {
        Part parts[2];
        int at{-1}; // Before the first part.
    };
    const auto work = std::make_shared<Work>();
    m_log->inBatches(this, [work, now = m_now()](LogbookStore& store) {
        if (work->at < 0) {
            for (const Program program : {Program::Pota, Program::Sota}) {
                State& state = work->parts[program == Program::Pota ? 0 : 1].state;
                state.activation = ActivationBook::latest(store, program).value_or(Activation());
                state.hunted = Activations::hunted(store, program);
            }
            work->at = 0;
            return true;
        }
        Part& part = work->parts[work->at];
        if (part.state.activation.isKnown()) {
            const bool more = ActivationBook::nextContacts(store, part.state.activation, now, part.after, part.contacts);
            part.problem = store.error();
            if (more) { return true; }
            part.state.progress = Activations::progressOf(part.state.activation, part.contacts);
            part.state.progress.problem = part.problem;
        }
        return ++work->at < 2;
    }, [this, log = m_log, saves = m_saves, day = today(), work] {
        if (log != m_log) { return; }
        m_reading = false;
        if (saves != m_saves) {
            // Begun before an activation started or finished here, and does
            // not know of it: a contact logged now would get the wrong place.
            read();
            return;
        }
        m_pota = work->parts[0].state;
        m_sota = work->parts[1].state;
        m_counted = true;
        m_day = day;
        const bool runs = m_pota.activation.isRunning() || m_sota.activation.isRunning();
        if (!runs) {
            m_timer.stop();
        } else if (!m_timer.isActive()) {
            m_timer.start();
        }
        emit changed();
        if (m_readAgain) { read(); }
    });
}

void ActivationInProgress::tick()
{
    if (today() != m_day) {
        read(); // A new day, with a count of its own.
    } else if (minutesLeftToday() <= kWarnMinutes) {
        emit changed();
    }
}

int ActivationInProgress::minutesLeftToday() const
{
    constexpr int kDaySeconds = 24 * 60 * 60;
    const int left = kDaySeconds - m_now().toUTC().time().msecsSinceStartOfDay() / 1000;
    return (left + 59) / 60;
}

QString ActivationInProgress::unavailableReason() const
{
    return m_log ? QString() : tr("Pair with the Core to use its logbook.");
}

void ActivationInProgress::save(const Activation& activation, Done done)
{
    m_log->ask<QString>(this, [activation](LogbookStore& store) {
        return ActivationBook::save(store, activation) ? QString() : store.error();
    }, [this, log = m_log, activation, done = std::move(done)](const QString& problem) {
        if (log == m_log && problem.isEmpty()) {
            // At once, so that the next contact has it.
            State& mine = activation.program == Program::Pota ? m_pota : m_sota;
            if (mine.activation.id != activation.id) { mine.progress = {}; }
            mine.activation = activation;
            ++m_saves;
            read();
            emit changed();
        }
        if (done) { done(problem); }
    });
}

void ActivationInProgress::start(Program program, const QString& typedReference, const QString& typedGrid, Done done)
{
    const auto refuse = [&done](const QString& why) {
        if (done) { done(why); }
    };
    if (const QString why = unavailableReason(); !why.isEmpty()) { return refuse(why); }
    if (isRunning(program)) { return refuse(tr("Finish %1 first.").arg(activation(program).reference)); }
    Activation next;
    next.reference = Activations::reference(program, typedReference);
    if (next.reference.isEmpty()) {
        return refuse(program == Program::Pota ? tr("Enter a park such as US-0001. Put a comma between two parks.")
                                               : tr("Enter a summit such as W1/AM-001."));
    }
    const QString grid = typedGrid.trimmed();
    if (!grid.isEmpty() && !GreatCircle::fromMaidenhead(grid)) {
        return refuse(tr("Enter a grid square such as EM85 or EM85aa, or leave it empty."));
    }
    next.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    next.program = program;
    next.startUtc = m_now().toUTC();
    next.grid = ContactFields::normalized(QStringLiteral("GRIDSQUARE"), grid);
    save(next, std::move(done));
}

void ActivationInProgress::finish(Program program, Done done)
{
    Activation ended = activation(program);
    if (!ended.isRunning() || !m_log) {
        if (done) { done(unavailableReason()); }
        return;
    }
    ended.endUtc = m_now().toUTC();
    save(ended, std::move(done));
}

QMap<QString, QString> ActivationInProgress::fields() const
{
    QMap<QString, QString> out;
    if (isRunning(Program::Pota)) {
        out.insert(QStringLiteral("MY_POTA_REF"), m_pota.activation.reference);
        if (!m_pota.activation.grid.isEmpty()) { out.insert(QStringLiteral("MY_GRIDSQUARE"), m_pota.activation.grid); }
    }
    if (isRunning(Program::Sota)) {
        out.insert(QStringLiteral("MY_SOTA_REF"), m_sota.activation.reference);
        if (!m_sota.activation.grid.isEmpty()) { out.insert(QStringLiteral("MY_GRIDSQUARE"), m_sota.activation.grid); }
    }
    return out;
}

void ActivationInProgress::addTo(QMap<QString, QString>& contact) const
{
    QMap<QString, QString> portable = fields();
    if (portable.isEmpty()) { return; }
    const QString grid = QStringLiteral("MY_GRIDSQUARE");
    const QString had = contact.value(grid).trimmed();
    if (!portable.contains(grid)) {
        // Where the operator is was not said. The grid here is that of home.
        Activations::leaveOutOwnGrid(contact);
    } else if (had.size() > portable.value(grid).size() && had.startsWith(portable.value(grid), Qt::CaseInsensitive)) {
        portable.remove(grid); // A finer grid within the same square says more.
    }
    contact.insert(portable);
    const QString own = ownCall();
    if (!own.isEmpty() && !contact.contains(QStringLiteral("STATION_CALLSIGN"))) {
        contact.insert(QStringLiteral("STATION_CALLSIGN"), own);
    }
}

QString ActivationInProgress::ownCall()
{
    return AppSettings::instance().value(QStringLiteral("User/Callsign")).toString().trimmed().toUpper();
}

void ActivationInProgress::makeFiles(Program program, bool chaser, std::function<void(ActivationFiles)> done)
{
    const Activation activation = this->activation(program);
    if (!m_log || (!chaser && !activation.isKnown())) {
        ActivationFiles none;
        none.problem = m_log ? tr("There are no contacts for a file.") : unavailableReason();
        done(none);
        return;
    }
    struct Work {
        ActivationBook::Place after;
        QVector<LogContact> contacts;
        QString problem;
    };
    const auto work = std::make_shared<Work>();
    const std::optional<Activation> from = chaser ? std::nullopt : std::optional<Activation>(activation);
    m_log->inBatches(this, [work, from, now = m_now()](LogbookStore& store) {
        const bool more = ActivationBook::nextContacts(store, from, now, work->after, work->contacts);
        work->problem = store.error();
        return more;
    }, [work, activation, chaser, day = today(), done = std::move(done)] {
        ActivationFiles out;
        if (work->problem.isEmpty()) {
            out = chaser ? LogFiles::chaserFile(work->contacts, ownCall(), day)
                         : LogFiles::activationFiles(activation, work->contacts, ownCall());
        } else {
            out.problem = work->problem;
        }
        done(out);
    });
}

} // namespace NereusSDR
