// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original facts worked out from a logged contact.
#pragma once
#include "core/logbook/LogTypes.h"

#include <QStringList>

namespace NereusSDR::ContactFields {

// A record carries this field, set to Y, once the operator has corrected its
// COUNTRY. Without it COUNTRY came from QRZ or another program, and cty.dat
// is believed first. Whatever saves an operator's change to COUNTRY sets it.
constexpr auto kCountryCorrected = "APP_NEREUS_COUNTRY_CORRECTED";

// "PHONE", "CW" or "DATA". Empty when the contact has no mode at all.
NEREUS_CORE_EXPORT QString modeGroup(const QString& mode, const QString& submode);

struct Derived {
    // The DXCC entity that awards count. An entity cty.dat marks for WAE only
    // is reported as its DXCC parent. A station at sea or in the air (/MM,
    // /AM) has none.
    QString country, entityPrefix, continent, state, grid;
    int cqZone{0}, ituZone{0}; // 0 when not known.
};
NEREUS_CORE_EXPORT Derived derive(const LogEntry& entry);

// The band of a frequency as ADIF names it ("20m"), or empty.
NEREUS_CORE_EXPORT QString bandOf(double freqMHz);

// One spelling for values that mean the same: capital letters for coded
// fields, frequencies in hertz, grid letters as FN31pr. Names, places and
// comments keep their letters.
NEREUS_CORE_EXPORT QString normalized(const QString& adifName, const QString& value);
// Compares normalized values, and times to the minute when either has no seconds.
NEREUS_CORE_EXPORT bool sameValue(const QString& adifName, const QString& a, const QString& b);

// The mode as an operator names it, which is the submode where there is one,
// and MODE and SUBMODE for such a name: "LSB" is SSB and LSB, "FT4" is MFSK
// and FT4.
NEREUS_CORE_EXPORT QString modeName(const QString& mode, const QString& submode);
NEREUS_CORE_EXPORT QPair<QString, QString> modeNamed(const QString& name);
// The bands, longest wave first, and the DXCC entities by name.
NEREUS_CORE_EXPORT QStringList bandNames();
NEREUS_CORE_EXPORT QStringList countryNames();

// What is wrong with a contact, in plain words, each with the ADIF name of the
// detail it is about. With `now`, a time that is still to come is wrong too.
struct Problem {
    QString field, words;
};
NEREUS_CORE_EXPORT QVector<Problem> findProblems(const LogEntry& entry, const QDateTime& now = {});
// What is wrong with a contact the operator is about to save, in plain words.
NEREUS_CORE_EXPORT QStringList problems(const LogEntry& entry);

} // namespace NereusSDR::ContactFields
