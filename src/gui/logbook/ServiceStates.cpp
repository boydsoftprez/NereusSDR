// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original states of the logging services.
#include "ServiceStates.h"

#include "models/logbook/LogbookAccess.h"

#include <QJsonArray>

namespace NereusSDR {

namespace {
constexpr int kLaterMs = 1000; // A log that is busy changes many times a second.
}

ServiceStates::ServiceStates(LogbookAccess* logbook, const QStringList& services, QObject* parent)
    : QObject(parent), m_logbook(logbook), m_services(services)
{
    m_later.setSingleShot(true);
    m_later.setInterval(kLaterMs);
    connect(&m_later, &QTimer::timeout, this, &ServiceStates::refresh);
    if (!logbook) { return; }
    connect(logbook, &LogbookAccess::documentChanged, this, [this] {
        if (m_watching && !m_later.isActive()) { m_later.start(); }
        emit changed();
    });
    connect(logbook, &LogbookAccess::stateChanged, this, [this] {
        m_answers.clear();
        if (m_watching) { refresh(); }
        emit changed();
    });
}

void ServiceStates::watch(bool on)
{
    m_watching = on;
    if (on) {
        refresh();
    } else {
        m_later.stop();
    }
}

void ServiceStates::refresh()
{
    if (!m_logbook) { return; }
    for (const QString& service : m_services) {
        m_logbook->ask({{"type", "service"}, {"service", service}, {"do", "state"}},
                       [self = QPointer<ServiceStates>(this), service](const QJsonObject& answer) {
            if (!self) { return; }
            const QJsonObject now = answer.value("ok").toBool() ? answer : QJsonObject{{"failed", answer}};
            if (self->m_answers.value(service) == now) { return; }
            self->m_answers.insert(service, now);
            emit self->changed();
        });
    }
}

QJsonObject ServiceStates::of(const QString& service) const
{
    QJsonObject out = m_answers.value(service);
    if (!m_logbook) { return out; }
    // What the Core tells by itself is newer.
    for (const QJsonValue& value : m_logbook->document().value("services").toArray()) {
        const QJsonObject one = value.toObject();
        if (one.value("id").toString() != service) { continue; }
        for (auto it = one.begin(); it != one.end(); ++it) { out.insert(it.key(), it.value()); }
    }
    return out;
}

} // namespace NereusSDR
