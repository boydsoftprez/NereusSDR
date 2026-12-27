// SPDX-License-Identifier: GPL-3.0-or-later
//
// NereusSDR - CtyDatParser: AD1C / K1EA cty.dat country-file parser.
//
// Ported from AetherSDR src/core/CtyDatParser.h [@0cd4559].
// AetherSDR is (C) its contributors and is licensed GPL-3.0-or-later
// (see https://github.com/ten9876/AetherSDR/blob/main/LICENSE).
//
// Modification history (NereusSDR):
//   2026-05-10  J.J. Boyd / KG4VCF  Phase 3J-2 Task C1. Initial port.
//                                    AetherSDR's "AetherSDR" namespace
//                                    becomes "NereusSDR". DxccEntity
//                                    fields (primaryPrefix, name,
//                                    continent, cqZone, ituZone) and
//                                    the public surface (loadFromFile,
//                                    loadFromResource,
//                                    resolvePrimaryPrefix,
//                                    entityByPrefix, entityCount,
//                                    isLoaded) follow upstream
//                                    byte-for-byte. AI tooling:
//                                    Anthropic Claude Code.
//   2026-10-07  J.J. Boyd / KG4VCF  Rotor control, bearings: DxccEntity
//                                    gains latitude and longitude
//                                    (cty.dat columns 5 and 6, longitude
//                                    turned from + west to + east);
//                                    <lat/long> alias overrides kept per
//                                    prefix or exact call;
//                                    positionForCallsign. AI tooling:
//                                    Anthropic Claude Code.
//   2026-12-22  J.J. Boyd / KG4VCF  Station logbook: the (CQ), [ITU] and
//                                    {continent} overrides are kept per
//                                    alias; entityForExactCallsign,
//                                    entityForPrefix, isAlias and
//                                    entityByName. The upstream lookups
//                                    are unchanged. AI tooling: Anthropic
//                                    Claude Code.

#pragma once

#include "GreatCircle.h"

#include <QString>
#include <QHash>
#include <QSet>

#include <optional>

namespace NereusSDR {

// From AetherSDR src/core/CtyDatParser.h:9-15 [@0cd4559]
struct DxccEntity {
    QString primaryPrefix;   // e.g. "G"
    QString name;            // e.g. "England"
    QString continent;       // e.g. "EU"
    int     cqZone{0};
    int     ituZone{0};
    // NereusSDR addition: entity position from the header line, degrees,
    // latitude + north, longitude + east (cty.dat writes + west).
    double  latitude{0.0};
    double  longitude{0.0};
};

// From AetherSDR src/core/CtyDatParser.h:17-49 [@0cd4559]
//
// ---------------------------------------------------------------------------
// CtyDatParser
//
// Parses the AD1C cty.dat file and resolves callsigns to DXCC entities via
// longest-prefix matching.  Load once at startup; queries are O(prefix_len).
// ---------------------------------------------------------------------------
class CtyDatParser {
public:
    // Returns true on success.
    bool loadFromFile(const QString& path);
    bool loadFromResource(const QString& resourcePath);   // e.g. ":/cty.dat"

    // Resolve callsign -> primary prefix of matched entity ("G", "VK", …)
    // Returns empty string if no match.
    QString resolvePrimaryPrefix(const QString& callsign) const;

    // Look up entity details by primary prefix.
    const DxccEntity* entityByPrefix(const QString& primaryPrefix) const;

    // NereusSDR addition: position for a callsign. A <lat/long> override
    // on the prefix or exact-call alias that matched wins over the entity's
    // header position. std::nullopt when the callsign resolves to nothing.
    std::optional<GeoPosition> positionForCallsign(const QString& callsign) const;

    // NereusSDR additions for the logbook. Each returned entity carries the
    // matched alias's own zones and continent where cty.dat gives them.
    // The whole callsign, slashes included, listed as an exact call ("=").
    std::optional<DxccEntity> entityForExactCallsign(const QString& callsign) const;
    // The longest prefix of one part of a callsign (no slash).
    std::optional<DxccEntity> entityForPrefix(const QString& part) const;
    // Is this, whole, one of the listed prefixes?
    bool isAlias(const QString& part) const;
    const DxccEntity* entityByName(const QString& name) const;
    // Every DXCC entity by name, in the order of the alphabet.
    QStringList dxccNames() const;

    int entityCount() const { return m_entityByPrefix.size(); }
    bool isLoaded()   const { return !m_entityByPrefix.isEmpty(); }

private:
    void parse(const QStringList& lines);

    // NereusSDR addition: the alias a callsign matched, with its override.
    struct Match {
        QString primaryPrefix;
        std::optional<GeoPosition> positionOverride;
    };
    Match resolveMatch(const QString& callsign) const;

    // exact-match table:  "=VK9XX"  -> primaryPrefix
    QHash<QString, QString> m_exactMatch;
    // prefix table: "VK9X" -> primaryPrefix
    QHash<QString, QString> m_prefixTable;
    // entity details keyed by primaryPrefix
    QHash<QString, DxccEntity> m_entityByPrefix;
    int m_maxPrefixLen{0};
    // NereusSDR addition: <lat/long> overrides keyed like the tables above.
    QHash<QString, GeoPosition> m_exactPosition;
    QHash<QString, GeoPosition> m_prefixPosition;
    // NereusSDR addition: (CQ), [ITU] and {continent} overrides, likewise.
    struct ZoneOverride {
        int cqZone{0};
        int ituZone{0};
        QString continent;
    };
    static ZoneOverride zoneOverride(const QString& raw);
    std::optional<DxccEntity> withOverride(const QString& primaryPrefix, const ZoneOverride& zones) const;
    QHash<QString, ZoneOverride> m_exactZones;
    QHash<QString, ZoneOverride> m_prefixZones;
};

} // namespace NereusSDR
