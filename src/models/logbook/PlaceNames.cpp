// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original names of parks and summits in a window.
#include "PlaceNames.h"

#include "core/logbook/SummitList.h"
#include "models/logbook/LogbookAccess.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QThreadPool>
#include <QUuid>

#include <algorithm>

namespace NereusSDR {
namespace {

QStringList listed(const QString& references)
{
    QStringList out;
    for (const QString& part : references.split(u',', Qt::SkipEmptyParts)) {
        if (const QString one = part.trimmed().toUpper(); !one.isEmpty()) { out << one; }
    }
    return out;
}

} // namespace

PlaceNames::PlaceNames(QObject* parent) : QObject(parent)
{
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &PlaceNames::flush);
}

void PlaceNames::setLogbook(LogbookAccess* logbook)
{
    if (m_logbook == logbook) { return; }
    if (m_logbook) { disconnect(m_logbook, nullptr, this, nullptr); }
    m_logbook = logbook;
    const auto again = [this] {
        for (Kind* const kind : {&m_parks, &m_summits}) { kind->rest = QDeadlineTimer(0); }
        flush();
    };
    if (logbook) { connect(logbook, &LogbookAccess::stateChanged, this, again); }
    again();
}

QString PlaceNames::name(const QString& reference)
{
    const QString one = reference.trimmed().toUpper();
    if (one.isEmpty()) { return {}; }
    Kind& kind = one.contains(u'/') ? m_summits : m_parks;
    if (const auto known = kind.known.constFind(one); known != kind.known.cend()) { return *known; }
    if (!kind.wanted.contains(one)) {
        kind.wanted.insert(one);
        if (kind.rest.hasExpired()) { m_timer.start(kSettleMs); }
    }
    return {};
}

QString PlaceNames::words(const QString& park, const QString& summit)
{
    const auto named = [this](const QString& references) {
        QStringList out;
        for (const QString& one : listed(references)) { out << QString(one + u' ' + name(one)).trimmed(); }
        return out;
    };
    QStringList parts;
    const QStringList parks = named(park);
    const QStringList summits = named(summit);
    if (!parks.isEmpty()) { parts << (parks.size() > 1 ? tr("Parks %1") : tr("Park %1")).arg(parks.join(QStringLiteral(", "))); }
    if (!summits.isEmpty()) { parts << tr("Summit %1").arg(summits.join(QStringLiteral(", "))); }
    return parts.join(QStringLiteral(" · "));
}

QString PlaceNames::shortWords(const QString& park, const QString& summit)
{
    QStringList parts;
    const QStringList parks = listed(park);
    if (!parks.isEmpty()) { parts << (parks.size() > 1 ? tr("Parks %1") : tr("Park %1")).arg(parks.join(QStringLiteral(", "))); }
    if (!summit.isEmpty()) { parts << tr("Summit %1").arg(summit); }
    return parts.join(QStringLiteral(" · "));
}

void PlaceNames::flush()
{
    if (!m_logbook || m_logbook->state() != LogbookAccess::State::Ready) { return; }
    qint64 next = -1;
    for (Kind* const kind : {&m_parks, &m_summits}) {
        if (kind->wanted.isEmpty() || kind->asking) { continue; }
        if (kind->rest.hasExpired()) {
            ask(*kind);
        } else {
            next = next < 0 ? kind->rest.remainingTime() : std::min(next, kind->rest.remainingTime());
        }
    }
    if (next >= 0) { m_timer.start(static_cast<int>(next) + 1); }
}

void PlaceNames::ask(Kind& kind)
{
    QStringList these = kind.wanted.values();
    these = these.mid(0, PlaceList::kMostReferences);
    kind.asking = true;
    m_logbook->ask({{"type", "service"}, {"service", kind.service}, {"do", "places"},
                    {"references", QJsonArray::fromStringList(these)}},
                   [self = QPointer<PlaceNames>(this), which = &kind, these](const QJsonObject& reply) {
        if (!self) { return; }
        which->asking = false;
        if (!reply.value("ok").toBool()) {
            which->rest = QDeadlineTimer(reply.value("soon").toBool() ? kSoonMs : kLaterMs);
            self->m_timer.start(kSettleMs); // Which finds out how long that is.
            return;
        }
        for (const QString& one : these) {
            which->known.insert(one, QString());
            which->wanted.remove(one);
        }
        for (const QJsonValue& row : reply.value("places").toArray()) {
            which->known.insert(row.toArray().at(0).toString(), row.toArray().at(1).toString());
        }
        if (!which->wanted.isEmpty()) { self->m_timer.start(kSettleMs); }
        emit self->changed();
    });
}

// ---- the operator's own file -----------------------------------------------

void PlaceNames::useSummitsFile(const QString& path, std::function<void(QString, int)> done)
{
    if (!m_logbook || m_logbook->state() != LogbookAccess::State::Ready) {
        done(m_logbook ? m_logbook->unavailableReason() : tr("Pair with the Core to use its logbook."), 0);
        return;
    }
    // A large file, so on a thread of its own.
    QThreadPool::globalInstance()->start([self = QPointer<PlaceNames>(this), path, done = std::move(done)] {
        QString problem;
        const QByteArray packed = SummitList::packed(path, &problem);
        // To the program, and there to this window if it still is.
        QMetaObject::invokeMethod(qApp, [self, packed, problem, done] {
            if (!self) { return; }
            if (packed.isEmpty()) {
                done(problem, 0);
                return;
            }
            self->putSummits(packed, QUuid::createUuid().toString(QUuid::WithoutBraces), 0, done);
        }, Qt::QueuedConnection);
    });
}

void PlaceNames::putSummits(const QByteArray& packed, const QString& id, int part,
                            const std::function<void(QString, int)>& done)
{
    if (!m_logbook) {
        done(tr("Pair with the Core to use its logbook."), 0);
        return;
    }
    const int parts = static_cast<int>((packed.size() + SummitList::kPartBytes - 1) / SummitList::kPartBytes);
    const QByteArray data = packed.mid(static_cast<qsizetype>(part) * SummitList::kPartBytes, SummitList::kPartBytes);
    m_logbook->ask({{"type", "service"}, {"service", "sota"}, {"do", "put"}, {"id", id}, {"part", part}, {"parts", parts},
                    {"data", QString::fromLatin1(data.toBase64())}},
                   [self = QPointer<PlaceNames>(this), packed, id, part, parts, done](const QJsonObject& reply) {
        if (!self) { return; }
        if (!reply.value("ok").toBool()) {
            done(reply.value("reason").toString(), 0);
            return;
        }
        if (part + 1 < parts) {
            self->putSummits(packed, id, part + 1, done);
            return;
        }
        // What was not listed before may be now.
        self->m_summits.known.clear();
        self->m_summits.rest = QDeadlineTimer(0);
        emit self->changed();
        self->flush();
        done({}, reply.value("count").toInt());
    });
}

} // namespace NereusSDR
