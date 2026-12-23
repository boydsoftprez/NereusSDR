// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original contest logging.
#include "ContestInProgress.h"

#include "ContactInProgress.h"
#include "core/LogbookStore.h"
#include "core/logbook/ContactFields.h"
#include "core/logbook/LogbookWorker.h"

#include <QTimeZone>

#include <utility>

namespace NereusSDR {

ContestInProgress::ContestInProgress(ContactInProgress* contact, std::function<QDateTime()> now)
    : QObject(contact), m_contact(contact), m_now(std::move(now))
{
    m_patience.setSingleShot(true);
    m_patience.setInterval(kNumberMs);
    connect(&m_patience, &QTimer::timeout, this, &ContestInProgress::giveNumber);
    m_rate.setInterval(kRateMs);
    connect(&m_rate, &QTimer::timeout, this, &ContestInProgress::readScore);
}

void ContestInProgress::setLogbook(LogbookAccess* logbook)
{
    if (m_logbook) { disconnect(m_logbook, nullptr, this, nullptr); }
    m_logbook = logbook;
    if (logbook) {
        connect(logbook, &LogbookAccess::changed, this, &ContestInProgress::readScore);
        connect(logbook, &LogbookAccess::documentChanged, this, &ContestInProgress::follow);
        connect(logbook, &LogbookAccess::stateChanged, this, [this] {
            // Nothing answers any more, so nothing waits for it.
            if (m_logbook->state() != LogbookAccess::State::Ready) { giveNumber(); }
            follow();
            if (!m_contact->call().isEmpty()) { reserveNumber(); }
            emit changed();
        });
    }
    follow();
}

void ContestInProgress::follow()
{
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    if (log != m_log) {
        // Another log, with contests of its own.
        m_log = log;
        giveNumber();
        m_number = 0;
        m_numberAsked = false;
        m_reading = false;
        m_scoreKnown = false;
        m_score = {};
        m_latest.clear();
        const bool was = m_session.isKnown();
        m_session = {};
        if (was) {
            m_contact->setContest({});
            emit changed();
        }
        // As it was when the Core was last there.
        if (log) {
            log->ask<ContestSession>(this, [](LogbookStore& store) {
                return ContestBook::latest(store).value_or(ContestSession());
            }, [this, log = QPointer<LogbookWorker>(log)](ContestSession session) {
                session.rev = 0; // Whatever the Core says is newer.
                if (log == m_log && !m_session.isKnown()) { take(session, false); }
            });
        }
    }
    if (!m_logbook) { return; }
    const ContestSession said = ContestSession::fromJson(m_logbook->document().value("contest").toObject());
    // One that was read before the last answer is older than that.
    const bool newer = said.id == m_session.id ? said.rev > m_session.rev : said.started >= m_session.started;
    if (said.isKnown() && (!m_session.isKnown() || newer)) { take(said, true); }
}

void ContestInProgress::take(const ContestSession& session, bool fromCore)
{
    if (!session.isKnown() || session == m_session) { return; }
    if (session.id != m_session.id) {
        giveNumber();
        m_number = 0;
        m_numberAsked = false;
        m_scoreKnown = false;
        m_latest.clear();
    }
    m_session = session;
    m_contact->setContest(session.isRunning() ? session.contest : QString(), session.started);
    if (session.isRunning()) {
        m_rate.start();
        if (!m_contact->call().isEmpty()) { reserveNumber(); }
    } else {
        m_rate.stop();
    }
    if (fromCore && m_log) {
        m_log->ask<bool>(this, [session](LogbookStore& store) {
            ContestBook::remember(store, session);
            return true;
        }, {});
    }
    readScore();
    emit changed();
}

// ---- starting and ending --------------------------------------------------

QString ContestInProgress::unavailableReason() const
{
    if (!m_logbook || !m_logbook->log()) { return tr("Pair with the Core to use its logbook."); }
    return m_logbook->state() == LogbookAccess::State::Ready ? QString() : m_logbook->unavailableReason();
}

void ContestInProgress::request(const QString& what, QJsonObject more, Done done)
{
    if (const QString why = unavailableReason(); !why.isEmpty()) {
        if (done) { done(why); }
        return;
    }
    more.insert("type", "contest");
    more.insert("do", what);
    m_logbook->ask(more, [self = QPointer<ContestInProgress>(this), log = m_log, done = std::move(done)](const QJsonObject& reply) {
        if (!self || log != self->m_log) { return; }
        self->take(ContestSession::fromJson(reply.value("contest").toObject()), true);
        const QString why = reply.value("reason").toString();
        if (done) { done(reply.value("ok").toBool() ? QString() : why.isEmpty() ? tr("The Core could not do this.") : why); }
    });
}

void ContestInProgress::start(ContestSession session, Done done)
{
    session.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    request(QStringLiteral("start"), {{"contest", session.toJson()}}, std::move(done));
}

void ContestInProgress::change(ContestSession session, Done done)
{
    session.id = m_session.id;
    request(QStringLiteral("change"), {{"contest", session.toJson()}}, std::move(done));
}

void ContestInProgress::end(Done done) { request(QStringLiteral("end"), {{"id", m_session.id}}, std::move(done)); }
void ContestInProgress::resume(Done done) { request(QStringLiteral("resume"), {{"id", m_session.id}}, std::move(done)); }

// ---- numbers --------------------------------------------------------------

void ContestInProgress::reserveNumber()
{
    if (!isRunning() || m_number > 0 || m_numberAsked || !unavailableReason().isEmpty()) { return; }
    m_numberAsked = true;
    m_logbook->ask({{"type", "contest"}, {"do", "number"}, {"id", m_session.id}},
                   [self = QPointer<ContestInProgress>(this), id = m_session.id](const QJsonObject& reply) {
        if (!self || self->m_session.id != id) { return; }
        self->m_numberAsked = false;
        self->m_number = reply.value("number").toInt();
        self->take(ContestSession::fromJson(reply.value("contest").toObject()), true);
        self->giveNumber();
        emit self->changed();
    });
}

void ContestInProgress::takeNumber(std::function<void(int)> done)
{
    m_wantsNumber = std::move(done);
    reserveNumber();
    if (!m_wantsNumber) { return; } // It was answered at once.
    if (m_number > 0 || !m_numberAsked) {
        giveNumber();
    } else {
        m_patience.start();
    }
}

void ContestInProgress::giveNumber()
{
    m_patience.stop();
    if (!m_wantsNumber) { return; }
    const auto done = std::exchange(m_wantsNumber, {});
    done(std::exchange(m_number, 0));
}

// ---- contacts -------------------------------------------------------------

QString ContestInProgress::expected(const QString& call, const QVector<LogContact>& earlier) const
{
    if (!isRunning() || call.isEmpty()) { return {}; }
    for (const LogContact& contact : earlier) {
        if (contact.entry.timeOn < m_session.started || contact.field("CONTEST_ID").toUpper() != m_session.contest) { continue; }
        const QString sent = Contests::exchange(m_session.contest, contact.field("SRX_STRING"));
        if (!sent.isEmpty()) { return sent; }
    }
    if (Contests::isFieldDay(m_session.contest)) { return {}; }
    LogEntry entry;
    entry.call = call;
    const int zone = ContactFields::derive(entry).cqZone;
    return zone > 0 ? Contests::exchange(m_session.contest, QString::number(zone)) : QString();
}

QHash<QString, QString> ContestInProgress::fields(const QString& received) const
{
    const QString exchange = Contests::exchange(m_session.contest, received);
    QHash<QString, QString> out{{"CONTEST_ID", m_session.contest}, {"STATION_CALLSIGN", m_session.call},
                                {"STX_STRING", m_session.sent}, {"SRX_STRING", exchange}};
    if (Contests::isFieldDay(m_session.contest)) {
        out.insert("CLASS", exchange.section(u' ', 0, 0));
        // DX is what a station without a section sends.
        const QString section = exchange.section(u' ', 1, 1);
        if (section != u"DX") { out.insert("ARRL_SECT", section); }
    } else {
        out.insert("CQZ", QString::number(exchange.toInt()));
    }
    return out;
}

QString ContestInProgress::outside(const QString& band, const QString& modeGroup) const
{
    if (!isRunning() || band.isEmpty() || modeGroup.isEmpty() || Contests::counts(m_session.contest, band, modeGroup)) { return {}; }
    return Contests::bands(m_session.contest).contains(band)
        ? tr("This mode is not in %1. A contact is logged but does not count.").arg(Contests::nameOf(m_session.contest))
        : tr("%1 is not in %2. A contact is logged but does not count.").arg(band, Contests::nameOf(m_session.contest));
}

// One reading at a time, and one after it for what changed meanwhile.
void ContestInProgress::readScore()
{
    if (!m_log || !m_session.isKnown()) { return; }
    if (m_reading) {
        m_readAgain = true;
        return;
    }
    m_reading = true;
    m_readAgain = false;
    m_log->ask<Read>(this, [session = m_session, now = m_now()](LogbookStore& store) {
        Read out;
        out.score = Contests::score(store, session, now);
        LogFilter filter;
        filter.contestId = session.contest;
        filter.from = session.started;
        out.latest = store.page(filter, {QStringLiteral("utc"), true}, 0, kLatest).rows;
        return out;
    }, [this, id = m_session.id, log = m_log](const Read& read) {
        if (log != m_log) { return; }
        m_reading = false;
        if (id == m_session.id) {
            m_score = read.score;
            m_latest = read.latest;
            m_scoreKnown = true;
            emit changed();
        } else {
            m_readAgain = true;
        }
        if (m_readAgain) { readScore(); }
    });
}

} // namespace NereusSDR
