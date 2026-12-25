// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original sending of contacts to LoTW through TQSL.
#include "LotwSigner.h"
#include "LogbookAccess.h"
#include "core/AppSettings.h"

#include <QJsonArray>

#include <algorithm>

namespace NereusSDR {
namespace {

constexpr int kSleepSec = 60 * 60;    // The most, for the clock and other computers.
constexpr int kReportAgainSec = 30;   // And longer each time.
constexpr int kMostReports = 100;     // The Core lends the contacts again by then.

} // namespace

LotwSigner::LotwSigner(LogbookAccess* logbook, QObject* parent) : QObject(parent), m_logbook(logbook)
{
    m_runner.setChosen(AppSettings::instance().value(QString::fromLatin1(kProgramKey)).toString());
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &LotwSigner::step);
    if (!logbook) { return; }
    connect(logbook, &LogbookAccess::stateChanged, this, [this] {
        // What was asked of a Core that went away may never be answered.
        ++m_turn;
        m_asking = false;
        work();
    });
    work();
}

bool LotwSigner::choose(const QString& path)
{
    if (!path.isEmpty() && TqslRunner::programIn(path).isEmpty()) { return false; }
    AppSettings::instance().setValue(QString::fromLatin1(kProgramKey), path);
    m_runner.setChosen(path);
    emit changed();
    work();
    return true;
}

void LotwSigner::work()
{
    if (!m_asking && !m_runner.busy()) { m_timer.start(0); }
}

void LotwSigner::sleep(int seconds) { m_timer.start(std::clamp(seconds, 1, kSleepSec) * 1000); }

void LotwSigner::ask(QJsonObject request, std::function<void(QJsonObject)> done)
{
    request.insert("type", "service");
    request.insert("service", "lotw");
    m_asking = true;
    m_logbook->ask(request, [this, self = QPointer<LotwSigner>(this), turn = m_turn, done = std::move(done)](const QJsonObject& answer) {
        if (!self || turn != m_turn) { return; }
        m_asking = false;
        done(answer);
    });
}

void LotwSigner::step()
{
    // The Core coming back wakes this.
    if (m_asking || m_runner.busy() || !m_logbook || m_logbook->state() != LogbookAccess::State::Ready) { return; }
    if (!m_lease.isNull()) {
        report();
        return;
    }
    ask({{"do", "state"}}, [this](const QJsonObject& state) {
        if (state.value("ok").toBool() && state.value("enabled").toBool() && state.value("waiting").toInt() > 0) {
            take();
        } else {
            sleep(kSleepSec);
        }
    });
}

void LotwSigner::take()
{
    QJsonObject request{{"do", "take"}};
    if (m_runner.find().isEmpty()) {
        request.insert("tqsl", false);
    } else {
        // Only these can be signed here.
        QJsonArray names, stations;
        for (const TqslRunner::Location& location : m_runner.locations()) {
            names.append(location.name);
            // Another computer can have one of the same name for another station.
            stations.append(QJsonObject{{"name", location.name}, {"callsign", location.callsign}, {"grid", location.grid}});
        }
        request.insert("locations", names);
        request.insert("stations", stations);
    }
    ask(request, [this](const QJsonObject& lot) {
        if (lot.value("ok").toBool() && !lot.value("lease").toString().isEmpty()) {
            sign(lot);
        } else {
            sleep(lot.value("waitSec").toInt(kSleepSec));
        }
    });
}

void LotwSigner::sign(const QJsonObject& lot)
{
    const QUuid lease(lot.value("lease").toString());
    const QString name = lot.value("location").toString();
    const QVector<TqslRunner::Location> here = m_runner.locations();
    // What goes to the program is a name that it has, whatever the Core says.
    const bool known = std::any_of(here.cbegin(), here.cend(), [&name](const TqslRunner::Location& one) { return one.name == name; });
    if (lease.isNull() || !known) {
        sleep(kSleepSec);
        return;
    }
    m_runner.sign(lot.value("adif").toString().toUtf8(), name, [this, lease](TqslOutcome outcome) {
        m_lease = lease;
        m_outcome = TqslOutcome::nameOf(outcome.kind);
        emit changed();
        work();
    });
    emit changed();
}

void LotwSigner::report()
{
    ask({{"do", "report"}, {"lease", m_lease.toString(QUuid::WithoutBraces)}, {"outcome", m_outcome}},
        [this](const QJsonObject& answer) {
        if (!answer.value("ok").toBool() && ++m_reports < kMostReports) {
            sleep(kReportAgainSec * m_reports);
            return;
        }
        m_reports = 0;
        m_lease = QUuid();
        work();
    });
}

} // namespace NereusSDR
