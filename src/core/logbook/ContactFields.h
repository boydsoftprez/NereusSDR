// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original facts worked out from a logged contact.
#pragma once
#include "core/GreatCircle.h"
#include "core/logbook/LogTypes.h"

#include <QHash>
#include <QJsonObject>
#include <QStringList>

#include <optional>

namespace NereusSDR { class CtyDatParser; }

namespace NereusSDR::ContactFields {

// A record carries this field, set to Y, once the operator has corrected its
// COUNTRY. Without it COUNTRY came from QRZ or another program, and cty.dat
// is believed first. Whatever saves an operator's change to COUNTRY sets it.
constexpr auto kCountryCorrected = "APP_NEREUS_COUNTRY_CORRECTED";

// The station location a contact was logged from, by its id in `locations`.
constexpr auto kLocation = "APP_NEREUS_LOCATION";

// The one table of countries by callsign in this program. Reading it takes a
// while the first time, on whichever thread asks first.
NEREUS_CORE_EXPORT const CtyDatParser& countryTable();

NEREUS_CORE_EXPORT QStringList modeGroups();
// "PHONE", "CW" or "DATA". Empty when the contact has no mode at all.
NEREUS_CORE_EXPORT QString modeGroup(const QString& mode, const QString& submode);

// A station at sea or in the air ("/MM", "/AM") is in no country, state or
// zone, for awards, spots, the map and everything else. Only a country that
// the operator set on the contact (kCountryCorrected) says otherwise.
NEREUS_CORE_EXPORT bool isAtSeaOrInTheAir(const QString& call);

struct Derived {
    // The DXCC entity that awards count. An entity cty.dat marks for WAE only
    // is reported as its DXCC parent. isAtSeaOrInTheAir() has none of these
    // but a grid square.
    QString country, entityPrefix, continent, state, grid;
    int cqZone{0}, ituZone{0}; // 0 when not known.
};
NEREUS_CORE_EXPORT Derived derive(const LogEntry& entry);

// Where a contact is on a map: the middle of its grid square or, without one,
// the place cty.dat gives its country.
struct Place {
    GeoPosition position;
    bool fromGrid{false};
};
NEREUS_CORE_EXPORT std::optional<Place> placeOf(const LogEntry& entry);
// By Derived::entityPrefix.
NEREUS_CORE_EXPORT std::optional<GeoPosition> countryPosition(const QString& entityPrefix);

// Where a contest that counts by the Worked All Europe list has a callsign.
// None for a station at sea or in the air, and when cty.dat cannot tell.
struct ContestPlace {
    QString prefix; // "*IT9" for Sicily.
    QString dxcc;   // The DXCC entity it is in, "I" for that.
    QString continent;
};
NEREUS_CORE_EXPORT std::optional<ContestPlace> contestPlaceOf(const QString& call);

// The band of a frequency as ADIF names it ("20m"), or empty.
NEREUS_CORE_EXPORT QString bandOf(double freqMHz);

// The DXCC entity with this name, as the log spells it, or empty.
NEREUS_CORE_EXPORT QString countryNamed(const QString& name);

// Where cty.dat has a callsign: its country, or a part of it. None when it
// cannot tell, and for isAtSeaOrInTheAir().
NEREUS_CORE_EXPORT std::optional<GeoPosition> positionOf(const QString& call);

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
// The same name for the screen, with FreeDV and digital voice in words.
NEREUS_CORE_EXPORT QString modeWords(const QString& mode, const QString& submode);
// The bands, longest wave first, and the DXCC entities by name.
NEREUS_CORE_EXPORT QStringList bandNames();
NEREUS_CORE_EXPORT QStringList countryNames();
// The 50 United States, their names by their ADIF codes.
NEREUS_CORE_EXPORT const QHash<QString, QString>& usStates();

// The DXCC entities, each with the prefix that Derived::entityPrefix has.
struct Country {
    QString prefix, name, continent;
};
NEREUS_CORE_EXPORT QVector<Country> countryList();

// What is wrong with a contact, in plain words, each with the ADIF name of the
// detail it is about. With `now`, a time that is still to come is wrong too.
struct Problem {
    QString field, words;
};
NEREUS_CORE_EXPORT QVector<Problem> findProblems(const LogEntry& entry, const QDateTime& now = {});
// The first thing wrong with a station location, by "name", "callsign" or
// "grid" as the log's locations have them.
NEREUS_CORE_EXPORT std::optional<Problem> findLocationProblem(const QJsonObject& location);
// What is wrong with a contact the operator is about to save, in plain words.
NEREUS_CORE_EXPORT QStringList problems(const LogEntry& entry);

} // namespace NereusSDR::ContactFields
