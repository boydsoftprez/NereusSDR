// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original states of the logging services.
#pragma once
#include "gui/NereusGuiExport.h"

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QTimer>

namespace NereusSDR {

class LogbookAccess;

// How each logging service of the Core is, for what shows it. The Core only
// tells of Wavelog by itself. The others are asked when `watch` is turned on,
// and again after the log or its state has changed. Nothing asks by the clock.
class NEREUS_GUI_EXPORT ServiceStates final : public QObject {
    Q_OBJECT
public:
    ServiceStates(LogbookAccess* logbook, const QStringList& services, QObject* parent);

    void watch(bool on);
    void refresh();
    // "state" (off, ok, waiting or broken), "problem", "waiting" and what else
    // the service answers. Empty while it is not known. "failed" has the answer
    // of a Core that did not say.
    QJsonObject of(const QString& service) const;

signals:
    void changed();

private:
    const QPointer<LogbookAccess> m_logbook;
    const QStringList m_services;
    QHash<QString, QJsonObject> m_answers;
    QTimer m_later;
    bool m_watching{false};
};

} // namespace NereusSDR
