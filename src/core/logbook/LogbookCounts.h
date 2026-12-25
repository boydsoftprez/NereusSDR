// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original figures about the station log for a support bundle.
#pragma once
#include "core/NereusCoreExport.h"

#include <QJsonObject>

namespace NereusSDR {

class LogbookStore;

// What a support bundle says of the station log: how many there are of
// everything and which kinds of errors the services have, by the names used in
// this program. Never what a contact, a question or a refusal says, nor an
// address, an account or a station's name.
struct NEREUS_CORE_EXPORT LogbookCounts {
    // For the log's thread. What cannot be read is left out.
    static QJsonObject in(LogbookStore& store);
};

} // namespace NereusSDR
