// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original contest log files. The format is Cabrillo
// 3.0, as wwrof.org/cabrillo had it on 22 December 2026, with the columns of
// cqww.com/cabrillo.htm.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/Contests.h"

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVector>

namespace NereusSDR {

// What stands above the contacts. An empty category is left out.
struct CabrilloHeader {
    ContestSession session;
    QString location;    // An ARRL or RAC section, or DX.
    QString categoryOperator, categoryAssisted, categoryBand, categoryPower, categoryTransmitter, categoryOverlay;
    qint64 claimedScore{0};
    QString club;
    QString name;
    QStringList address;   // At most six lines.
    QString email;
    QString operators;
    QStringList soapbox;
    QString createdBy; // The program and its version.
};

// What the operator has to know about a file.
struct NEREUS_CORE_EXPORT CabrilloNotes {
    QStringList spelled; // "The name is written as Lucja Muller."
    int notCounted{0};   // Contacts marked X-QSO, which sponsors leave out.
    bool madeUpFrequency{false};
    bool oneTransmitter{false}; // Of two, as the log does not say which.
    QString inWords() const; // Empty when there is nothing to say.
};

// Contacts in the order of time, dupes included: a sponsor takes those out
// without a penalty. Lines end with a line feed.
NEREUS_CORE_EXPORT QByteArray cabrillo(const CabrilloHeader& header, const QVector<LogContact>& contacts,
                                       CabrilloNotes* notes = nullptr);

// The same in parts, for a file that is written a few contacts at a time.
namespace Cabrillo {
NEREUS_CORE_EXPORT QByteArray start(const CabrilloHeader& header, CabrilloNotes& notes);
NEREUS_CORE_EXPORT QByteArray line(const CabrilloHeader& header, const LogContact& contact, CabrilloNotes& notes);
NEREUS_CORE_EXPORT QByteArray end();
// In the letters of ASCII. What has no such spelling is left out.
NEREUS_CORE_EXPORT QString plainLetters(const QString& text);
} // namespace Cabrillo

} // namespace NereusSDR
