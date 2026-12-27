// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook synchronization.
#pragma once

#include "core/NereusCoreExport.h"
#include <QObject>
#include <QString>
#include <QUuid>

#include <functional>

namespace NereusSDR {
class LogbookService;
struct LogDevice;
class WavelogUploads;

// The Core's half of logbook.exchange.v1, for the devices of version 1. Today's
// devices use version 2: RemoteLogbookAccess for the contacts, and a service
// request for how Wavelog is.
class NEREUS_CORE_EXPORT LogbookSync final {
public:
    // The Core's half of version 1: answers one logbook.exchange.v1 request on
    // the log's thread, and then runs `done` on the thread of `context` unless
    // that is gone. `session` names the session it came in, which gets one
    // backup before it adds many contacts.
    struct Served {
        bool accepted = false;
        QString reply;
        int added = 0;
        // Contacts went neither way.
        bool nothingCarried = false;
    };
    static void serve(LogbookService& logbook, const QString& input, WavelogUploads* uploader, const QUuid& session,
                      const LogDevice& device, QObject* context, std::function<void(Served)> done);
};
} // namespace NereusSDR
