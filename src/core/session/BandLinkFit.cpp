// no-port-check: NereusSDR-original.
// =================================================================
// src/core/session/BandLinkFit.cpp  (NereusSDR)
// =================================================================
//
// 2 m on the station link. See BandLinkFit.h.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-09-28: original implementation for NereusSDR by J.J. Boyd
//               (KG4VCF), 2 m as its own band (R-IOS-26, R-R3-49), with
//               AI-assisted implementation via Anthropic Claude Code.
//   2026-12-22: Transverters (VHF0-VHF13): their list and map entries go
//               with 2 m's. J.J. Boyd (KG4VCF), AI-assisted via Claude
//               Code.
//   2026-12-22: Transverters (VHF0-VHF13): forPeerWithoutTransverters,
//               forStationWithoutTransverters and the PA profile string.
//               J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// =================================================================

#include "core/session/BandLinkFit.h"

#include "core/PaProfile.h"
#include "models/Band.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QLatin1String>
#include <QString>
#include <QStringList>

#include <array>

namespace NereusSDR::BandLinkFit {

namespace {

enum class Direction { ToPeer, ToStation };

// What the reader does not know: 2 m (and with it the transverters' bands),
// or the transverters' bands alone.
struct Fit {
    Direction direction{Direction::ToPeer};
    bool transverters{false};
    StandInBands standIns{};
};

// The band number in `v` the reader does not know, or -1.
int unknownBand(const QJsonValue& v, const Fit& fit)
{
    if (!v.isDouble()) {
        return -1;
    }
    const double number = v.toDouble();
    if (!fit.transverters) {
        return number == static_cast<double>(k2mNumber) ? k2mNumber : -1;
    }
    const int band = static_cast<int>(number);
    return static_cast<double>(band) == number && band >= 0 && band < static_cast<int>(Band::Count)
            && isTransverterBand(static_cast<Band>(band))
        ? band : -1;
}

int standInFor(int band, const Fit& fit)
{
    return fit.transverters
        ? fit.standIns[static_cast<size_t>(transverterSlotForBand(static_cast<Band>(band)))]
        : kGenNumber;
}

bool isTransverterKey(const QString& key)
{
    for (int slot = 0; slot < kTransverterCount; ++slot) {
        if (key == bandKeyName(bandForTransverterSlot(slot))) {
            return true;
        }
    }
    return false;
}

// Properties whose value is one band number.
bool isBandNumberProperty(const QString& name)
{
    return name == QLatin1String("band") || name == QLatin1String("rxFilter0Band")
        || name == QLatin1String("rxFilter1Band") || name == QLatin1String("bandOutputsBand");
}

// AlexAntennaFacade's per-band antenna lists: one comma-separated entry per
// band: the 14 before 2 m, 2 m, then the transverters' bands.
bool isAntennaListProperty(const QString& name)
{
    return name == QLatin1String("rxAntennas") || name == QLatin1String("rxOnlyAntennas")
        || name == QLatin1String("txAntennas");
}

// TransmitModel's per-band watts: a JSON object keyed by bandKeyName.
bool isBandWattsProperty(const QString& name)
{
    return name == QLatin1String("powerByBandJson") || name == QLatin1String("tunePowerByBandJson");
}

// A PA profile's own setting: hardware/<mac>/pa/profile/<name>.
bool isPaProfileKey(const QString& name)
{
    return name.startsWith(QLatin1String("hardware/"))
        && name.contains(QLatin1String("/pa/profile/"));
}

QString compact(const QJsonValue& v)
{
    const QJsonDocument doc = v.isArray() ? QJsonDocument(v.toArray()) : QJsonDocument(v.toObject());
    return QString::fromUtf8(doc.toJson(QJsonDocument::Compact));
}

bool fitValue(QJsonValue& value, const Fit& fit);

// A string value that holds JSON (the catalogue, connectedDevices'
// listJson): fitted inside, and written back only when something changed.
bool fitJsonText(QJsonValue& value, const Fit& fit)
{
    const QString text = value.toString();
    if (text.isEmpty() || (text.front() != QLatin1Char('{') && text.front() != QLatin1Char('['))
        || (!fit.transverters && !text.contains(QLatin1String("27")))) {
        return false;
    }
    QJsonParseError error{};
    const QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8(), &error);
    if (error.error != QJsonParseError::NoError) {
        return false;
    }
    QJsonValue inner = doc.isArray() ? QJsonValue(doc.array()) : QJsonValue(doc.object());
    if (!fitValue(inner, fit)) {
        return false;
    }
    value = compact(inner);
    return true;
}

bool fitAntennaList(QJsonValue& value, const Fit& fit)
{
    if (!value.isString()) {
        return false;
    }
    QStringList parts = value.toString().split(QLatin1Char(','));
    if (parts.size() != kPerBandStateCount
        && (fit.transverters || parts.size() != kFirstTransverterStateSlot)) {
        return false;
    }
    parts.resize(fit.transverters ? kFirstTransverterStateSlot : kListEntriesWithout2m);
    value = parts.join(QLatin1Char(','));
    return true;
}

bool fitBandWatts(QJsonValue& value, const Fit& fit)
{
    if (!value.isString()) {
        return false;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(value.toString().toUtf8());
    if (!doc.isObject()) {
        return false;
    }
    QJsonObject object = doc.object();
    if (!fit.transverters) {
        object.remove(QLatin1String("2m"));
    }
    for (int slot = 0; slot < kTransverterCount; ++slot) {
        object.remove(bandKeyName(bandForTransverterSlot(slot)));
    }
    if (object.size() == doc.object().size()) {
        return false;
    }
    value = QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
    return true;
}

// One property entry ({"name": ..., "value": ...}).
bool fitPropertyEntry(QJsonObject& entry, const Fit& fit)
{
    const QString name = entry.value(QLatin1String("name")).toString();
    QJsonValue value = entry.value(QLatin1String("value"));
    bool changed = false;
    if (isAntennaListProperty(name)) {
        changed = fitAntennaList(value, fit);
    } else if (isBandWattsProperty(name)) {
        changed = fitBandWatts(value, fit);
    } else if (fit.transverters && isPaProfileKey(name)) {
        const QString fitted = paProfileWithoutTransverters(value.toString());
        changed = fitted != value.toString();
        value = fitted;
    } else if (fit.direction == Direction::ToPeer && isBandNumberProperty(name)) {
        if (const int band = unknownBand(value, fit); band >= 0) {
            value = standInFor(band, fit);
            changed = true;
        }
    } else if (fit.direction == Direction::ToPeer && fit.transverters
               && name == QLatin1String("paTransmitBand")) {
        // A PA row, not a band: no peer without transverters has theirs.
        if (value.toInt(-1) >= PaProfile::kFirstTransverterRow) {
            value = -1;
            changed = true;
        }
    } else if (fit.direction == Direction::ToPeer && value.isString()) {
        changed = fitJsonText(value, fit);
    }
    if (changed) {
        entry.insert(QLatin1String("value"), value);
    }
    return changed;
}

bool fitObject(QJsonObject& object, const Fit& fit)
{
    bool changed = false;
    if (object.contains(QLatin1String("name")) && object.contains(QLatin1String("value"))
        && object.value(QLatin1String("name")).isString()) {
        changed = fitPropertyEntry(object, fit);
    }
    if (fit.direction == Direction::ToStation) {
        // A window's own messages carry the lists and maps only as
        // property entries (in property.write and settings); nothing else
        // in them names 2 m.
        for (auto it = object.begin(); it != object.end(); ++it) {
            QJsonValue child = it.value();
            if ((child.isArray() || child.isObject()) && fitValue(child, fit)) {
                it.value() = child;
                changed = true;
            }
        }
        return changed;
    }
    if (fit.transverters && object.value(QLatin1String("id")) == QLatin1String("transverters")
        && object.value(QLatin1String("offered")).toBool()) {
        // The catalogue's Radio menu item: nothing this peer can open.
        object.insert(QLatin1String("offered"), false);
        changed = true;
    }
    if (fit.transverters) {
        // Objects keyed by band (the band stack's bands and places).
        for (int slot = 0; slot < kTransverterCount; ++slot) {
            const QString key = bandKeyName(bandForTransverterSlot(slot));
            if (object.contains(key)) {
                object.remove(key);
                changed = true;
            }
        }
    }
    for (auto it = object.begin(); it != object.end(); ++it) {
        const QString key = it.key();
        QJsonValue child = it.value();
        if (const int band = key == QLatin1String("band") ? unknownBand(child, fit) : -1;
            band >= 0) {
            it.value() = standInFor(band, fit);
            changed = true;
            continue;
        }
        if (key == QLatin1String("bands") && child.isArray()) {
            // The catalogue's band grid: the unknown bands' buttons left out.
            QJsonArray kept;
            bool dropped = false;
            for (const QJsonValue& entry : child.toArray()) {
                if (entry.isObject()
                    && unknownBand(entry.toObject().value(QLatin1String("id")), fit) >= 0) {
                    dropped = true;
                    continue;
                }
                kept.append(entry);
            }
            QJsonValue fitted = kept;
            const bool innerChanged = fitValue(fitted, fit);
            if (dropped || innerChanged) {
                it.value() = fitted;
                changed = true;
            }
            continue;
        }
        if ((child.isArray() || child.isObject()) && fitValue(child, fit)) {
            it.value() = child;
            changed = true;
        }
    }
    return changed;
}

bool fitValue(QJsonValue& value, const Fit& fit)
{
    if (value.isObject()) {
        QJsonObject object = value.toObject();
        if (!fitObject(object, fit)) {
            return false;
        }
        value = object;
        return true;
    }
    if (value.isArray()) {
        QJsonArray array = value.toArray();
        bool changed = false;
        for (qsizetype i = 0; i < array.size(); ++i) {
            QJsonValue element = array.at(i);
            // A labelled per-band row about 2 m (Setup's antenna rows) is
            // left out: shown as GEN it would be a second GEN row. A
            // slice's or device's band (no label) reads GEN instead.
            if (fit.direction == Direction::ToPeer && element.isObject()
                && element.toObject().contains(QLatin1String("label"))
                && unknownBand(element.toObject().value(QLatin1String("band")), fit) >= 0) {
                array.removeAt(i);
                --i;
                changed = true;
                continue;
            }
            // An entry filed under a transverter's band by name: a band
            // stack entry, a tune memory, a settings key of its own.
            if (fit.direction == Direction::ToPeer && fit.transverters && element.isObject()
                && (isTransverterKey(element.toObject().value(QLatin1String("band")).toString())
                    || isTransverterSettingsKey(
                        element.toObject().value(QLatin1String("name")).toString()))) {
                array.removeAt(i);
                --i;
                changed = true;
                continue;
            }
            if (fitValue(element, fit)) {
                array.replace(i, element);
                changed = true;
            }
        }
        if (!changed) {
            return false;
        }
        value = array;
        return true;
    }
    return false;
}

QByteArray fitWire(const QByteArray& wire, const Fit& fit)
{
    QJsonParseError error{};
    const QJsonDocument doc = QJsonDocument::fromJson(wire, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        return wire;
    }
    QJsonValue root = doc.object();
    if (!fitValue(root, fit)) {
        return wire;
    }
    return QJsonDocument(root.toObject()).toJson(QJsonDocument::Compact);
}

} // namespace

QByteArray forPeerWithout2m(const QByteArray& wire)
{
    // Every 2 m trace carries the number 27, an antenna list's fifteenth
    // entry or the "2m" key; a message with neither is sent as it is.
    if (!wire.contains("27") && !wire.contains("2m") && !wire.contains("Antennas")) {
        return wire;
    }
    return fitWire(wire, Fit{Direction::ToPeer});
}

QByteArray forStationWithout2m(const QByteArray& wire)
{
    if (!wire.contains("Antennas") && !wire.contains("ByBandJson")) {
        return wire;
    }
    return fitWire(wire, Fit{Direction::ToStation});
}

QByteArray forPeerWithoutTransverters(const QByteArray& wire, const StandInBands& standIns)
{
    // A trace is a list or map with the transverters' entries, their keys,
    // or one of their numbers: `:28` to `:41`, or a PA row from 14 up.
    bool named = wire.contains("VHF") || wire.contains("Antennas")
        || wire.contains("/pa/profile/") || wire.contains("/Transverters/")
        || wire.contains("paTransmitBand") || wire.contains("\"transverters\\\"");
    for (qsizetype i = wire.indexOf(':'); !named && i >= 0; i = wire.indexOf(':', i + 1)) {
        if (i + 2 >= wire.size() || wire.at(i + 1) < '2' || wire.at(i + 1) > '4'
            || wire.at(i + 2) < '0' || wire.at(i + 2) > '9') {
            continue;
        }
        const int number = (wire.at(i + 1) - '0') * 10 + (wire.at(i + 2) - '0');
        const char after = i + 3 < wire.size() ? wire.at(i + 3) : '\0';
        named = isTransverterBand(static_cast<Band>(number)) && after != '.'
            && !(after >= '0' && after <= '9');
    }
    return named ? fitWire(wire, Fit{Direction::ToPeer, true, standIns}) : wire;
}

QByteArray forStationWithoutTransverters(const QByteArray& wire)
{
    if (!wire.contains("Antennas") && !wire.contains("ByBandJson")
        && !wire.contains("/pa/profile/")) {
        return wire;
    }
    return fitWire(wire, Fit{Direction::ToStation, true});
}

bool isTransverterSettingsKey(const QString& key)
{
    if (!key.contains(QLatin1String("VHF")) && !key.contains(QLatin1String("Transverters"))) {
        return false;
    }
    const QStringList parts = key.split(QLatin1Char('/'));
    if (parts.size() > 3 && parts.at(0) == QLatin1String("hardware")
        && parts.at(2) == QLatin1String("Transverters")) {
        return true;
    }
    for (const QString& part : parts) {
        // A band's own key: `VHF3`, `BandVHF3` or `DisplayGridMax_VHF3`,
        // with a pan's suffix after it (`_1`). Not a profile's name.
        if (part.contains(QLatin1String("VHF"))
            && !(parts.size() > 3 && parts.at(2) == QLatin1String("pa"))) {
            for (int slot = 0; slot < kTransverterCount; ++slot) {
                const QString name = bandKeyName(bandForTransverterSlot(slot));
                const qsizetype at = part.indexOf(name);
                if (at < 0) {
                    continue;
                }
                const QChar after = at + name.size() < part.size() ? part.at(at + name.size())
                                                                   : QChar();
                if (!after.isDigit()) {
                    return true;
                }
            }
        }
    }
    return false;
}

namespace {

// Copies the older string's fields between a 339-field and a 171-field
// profile: the header, then rows 0..13 of the gains, adjusts and maximums.
void copyOlderFields(const QStringList& from, QStringList& to)
{
    const auto starts = [](qsizetype fields) {
        const int rows = fields == PaProfile::kSerializedFieldCount
            ? PaProfile::kBandCount : PaProfile::kFirstTransverterRow;
        return std::array<int, 3>{3, 3 + rows, 3 + rows + rows * PaProfile::kDriveSteps};
    };
    const std::array<int, 3> source = starts(from.size());
    const std::array<int, 3> target = starts(to.size());
    constexpr std::array<int, 3> kPerRow{1, PaProfile::kDriveSteps, 2};
    for (int i = 0; i < 3; ++i) {
        to[i] = from.at(i);
    }
    for (size_t column = 0; column < kPerRow.size(); ++column) {
        for (int i = 0; i < PaProfile::kFirstTransverterRow * kPerRow[column]; ++i) {
            to[target[column] + i] = from.at(source[column] + i);
        }
    }
}

} // namespace

QString paProfileWithoutTransverters(const QString& profile)
{
    const QStringList full = profile.split(QLatin1Char('|'));
    if (full.size() != PaProfile::kSerializedFieldCount) {
        return profile;
    }
    QStringList older(PaProfile::kSerializedFieldCountNoTransverters);
    copyOlderFields(full, older);
    return older.join(QLatin1Char('|'));
}

QString paProfileKeepingTransverters(const QString& stored, const QString& written)
{
    const QStringList older = written.split(QLatin1Char('|'));
    QStringList full = stored.split(QLatin1Char('|'));
    if (older.size() != PaProfile::kSerializedFieldCountNoTransverters
        || full.size() != PaProfile::kSerializedFieldCount) {
        return written;
    }
    copyOlderFields(older, full);
    return full.join(QLatin1Char('|'));
}

} // namespace NereusSDR::BandLinkFit
